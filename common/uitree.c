#include "uitree.h"

#include <string.h>
#include <libxml/parser.h>
#include <libxml/tree.h>

#define UITREE_ERROR (g_quark_from_static_string ("uitree-error"))

/* ---------- Eigenschaften und Signale ---------- */

UiProp *
uiprop_new (const char *name, const char *value)
{
  UiProp *prop = g_new0 (UiProp, 1);

  prop->name = g_strdup (name ? name : "");
  prop->value = g_strdup (value ? value : "");
  return prop;
}

static void
uiprop_free (gpointer data)
{
  UiProp *prop = data;

  g_free (prop->name);
  g_free (prop->value);
  g_free (prop);
}

UiProp *
uiprop_find (GPtrArray *props, const char *name)
{
  for (guint i = 0; i < props->len; i++) {
    UiProp *prop = g_ptr_array_index (props, i);

    if (g_str_equal (prop->name, name))
      return prop;
  }
  return NULL;
}

void
uiprop_set (GPtrArray *props, const char *name, const char *value)
{
  UiProp *prop = uiprop_find (props, name);

  if (prop == NULL) {
    g_ptr_array_add (props, uiprop_new (name, value));
    return;
  }

  g_free (prop->value);
  prop->value = g_strdup (value ? value : "");
}

void
uiprop_remove (GPtrArray *props, const char *name)
{
  UiProp *prop = uiprop_find (props, name);

  if (prop != NULL)
    g_ptr_array_remove (props, prop);
}

UiSignal *
uisignal_new (const char *name, const char *handler)
{
  UiSignal *signal = g_new0 (UiSignal, 1);

  signal->name = g_strdup (name ? name : "");
  signal->handler = g_strdup (handler ? handler : "");
  return signal;
}

static void
uisignal_free (gpointer data)
{
  UiSignal *signal = data;

  g_free (signal->name);
  g_free (signal->handler);
  g_free (signal->object);
  g_free (signal);
}

/* ---------- Knoten ---------- */

static void
uichild_free (gpointer data)
{
  UiChild *child = data;

  g_free (child->type);
  g_ptr_array_unref (child->props);
  uinode_free (child->node);
  g_free (child);
}

UiNode *
uinode_new (const char *class_name)
{
  UiNode *node = g_new0 (UiNode, 1);

  node->class_name = g_strdup (class_name);
  node->props = g_ptr_array_new_with_free_func (uiprop_free);
  node->signals = g_ptr_array_new_with_free_func (uisignal_free);
  node->children = g_ptr_array_new_with_free_func (uichild_free);
  node->extras = g_ptr_array_new_with_free_func (g_free);
  return node;
}

void
uinode_free (UiNode *node)
{
  if (node == NULL)
    return;

  g_free (node->class_name);
  g_free (node->id);
  g_ptr_array_unref (node->props);
  g_ptr_array_unref (node->signals);
  g_ptr_array_unref (node->children);
  g_ptr_array_unref (node->extras);
  g_free (node);
}

UiChild *
uinode_insert_child (UiNode *parent, int index, const char *type, UiNode *child)
{
  UiChild *entry = g_new0 (UiChild, 1);

  entry->type = g_strdup (type);
  entry->props = g_ptr_array_new_with_free_func (uiprop_free);
  entry->node = child;

  if (index < 0 || (guint) index >= parent->children->len)
    g_ptr_array_add (parent->children, entry);
  else
    g_ptr_array_insert (parent->children, index, entry);
  return entry;
}

UiChild *
uinode_add_child (UiNode *parent, const char *type, UiNode *child)
{
  return uinode_insert_child (parent, -1, type, child);
}

int
uinode_child_index (const UiNode *parent, const UiNode *child)
{
  for (guint i = 0; i < parent->children->len; i++) {
    UiChild *entry = g_ptr_array_index (parent->children, i);

    if (entry->node == child)
      return (int) i;
  }
  return -1;
}

gboolean
uinode_is_ancestor (const UiNode *ancestor, const UiNode *node)
{
  for (guint i = 0; i < ancestor->children->len; i++) {
    UiChild *child = g_ptr_array_index (ancestor->children, i);

    if (child->node == node || uinode_is_ancestor (child->node, node))
      return TRUE;
  }
  return FALSE;
}

/* ---------- Dokument ---------- */

static void
free_node_func (gpointer data)
{
  uinode_free (data);
}

UiDoc *
uidoc_new (void)
{
  UiDoc *doc = g_new0 (UiDoc, 1);

  doc->objects = g_ptr_array_new_with_free_func (free_node_func);
  doc->extras = g_ptr_array_new_with_free_func (g_free);
  return doc;
}

void
uidoc_free (UiDoc *doc)
{
  if (doc == NULL)
    return;

  g_ptr_array_unref (doc->objects);
  g_ptr_array_unref (doc->extras);
  g_free (doc);
}

/* ---------- Lesen ---------- */

static char *
xml_attr (xmlNode *node, const char *name)
{
  xmlChar *value = xmlGetProp (node, BAD_CAST name);
  char *result = value ? g_strdup ((char *) value) : NULL;

  xmlFree (value);
  return result;
}

static char *
xml_text (xmlNode *node)
{
  xmlChar *content = xmlNodeGetContent (node);
  char *result = g_strdup (content ? (char *) content : "");

  xmlFree (content);
  return result;
}

/* Das Element unverändert als XML-Text */
static char *
xml_raw (xmlDoc *doc, xmlNode *node)
{
  xmlBuffer *buffer = xmlBufferCreate ();
  char *result;

  xmlNodeDump (buffer, doc, node, 0, 0);
  result = g_strdup ((const char *) xmlBufferContent (buffer));
  xmlBufferFree (buffer);
  return result;
}

static gboolean
has_element_children (xmlNode *node)
{
  for (xmlNode *c = node->children; c; c = c->next) {
    if (c->type == XML_ELEMENT_NODE)
      return TRUE;
  }
  return FALSE;
}

/* Nur einfache Eigenschaften versteht das Modell, alles andere bleibt roh */
static gboolean
is_simple_property (xmlNode *elem)
{
  if (has_element_children (elem))
    return FALSE;

  for (xmlAttr *a = elem->properties; a; a = a->next) {
    if (!xmlStrEqual (a->name, BAD_CAST "name") && !xmlStrEqual (a->name, BAD_CAST "translatable"))
      return FALSE;
  }
  return TRUE;
}

static UiProp *
parse_property (xmlNode *elem)
{
  char *name = xml_attr (elem, "name");
  char *translatable = xml_attr (elem, "translatable");
  char *text = xml_text (elem);
  UiProp *prop = uiprop_new (name, text);

  prop->translatable = translatable != NULL
                       && (g_str_equal (translatable, "yes") || g_str_equal (translatable, "true")
                           || g_str_equal (translatable, "1"));

  g_free (name);
  g_free (translatable);
  g_free (text);
  return prop;
}

static gboolean
xml_bool_attr (xmlNode *elem, const char *name)
{
  g_autofree char *value = xml_attr (elem, name);

  return value != NULL
         && (g_str_equal (value, "yes") || g_str_equal (value, "true") || g_str_equal (value, "1"));
}

static UiSignal *
parse_signal (xmlNode *elem)
{
  g_autofree char *name = xml_attr (elem, "name");
  g_autofree char *handler = xml_attr (elem, "handler");
  UiSignal *signal = uisignal_new (name, handler);

  signal->object = xml_attr (elem, "object");
  signal->swapped = xml_bool_attr (elem, "swapped");
  signal->after = xml_bool_attr (elem, "after");
  return signal;
}

static UiNode *parse_object (xmlDoc *doc, xmlNode *elem, GError **error);

/* Gibt NULL zurück, wenn das Kind roh aufbewahrt wird oder ein Fehler auftrat (dann ist *error gesetzt) */
static UiChild *
parse_child (xmlDoc *doc, xmlNode *elem, GError **error)
{
  xmlNode *object = NULL;
  UiNode *node;
  UiChild *entry;

  for (xmlNode *c = elem->children; c; c = c->next) {
    if (c->type != XML_ELEMENT_NODE)
      continue;
    /* Alles außer genau einem <object> (z. B. <placeholder/>) bleibt roh */
    if (!xmlStrEqual (c->name, BAD_CAST "object") || object != NULL)
      return NULL;
    object = c;
  }

  if (object == NULL || xmlHasProp (object, BAD_CAST "ref") || xmlHasProp (elem, BAD_CAST "internal-child"))
    return NULL;

  node = parse_object (doc, object, error);
  if (node == NULL)
    return NULL;

  entry = g_new0 (UiChild, 1);
  entry->type = xml_attr (elem, "type");
  entry->props = g_ptr_array_new_with_free_func (uiprop_free);
  entry->node = node;

  /* GTK 4 schreibt Layout-Eigenschaften (z. B. Gitter-Zeile) in <layout> im Objekt */
  for (xmlNode *c = object->children; c; c = c->next) {
    if (c->type != XML_ELEMENT_NODE || !xmlStrEqual (c->name, BAD_CAST "layout"))
      continue;
    for (xmlNode *p = c->children; p; p = p->next) {
      if (p->type == XML_ELEMENT_NODE && xmlStrEqual (p->name, BAD_CAST "property"))
        g_ptr_array_add (entry->props, parse_property (p));
    }
  }

  return entry;
}

static UiNode *
parse_object (xmlDoc *doc, xmlNode *elem, GError **error)
{
  g_autofree char *class_name = xml_attr (elem, "class");
  UiNode *node;

  if (class_name == NULL) {
    g_set_error (error, UITREE_ERROR, 0, "<object> ohne class-Attribut (Zeile %u)", elem->line);
    return NULL;
  }

  node = uinode_new (class_name);
  node->id = xml_attr (elem, "id");

  for (xmlNode *c = elem->children; c; c = c->next) {
    if (c->type != XML_ELEMENT_NODE)
      continue;

    if (xmlStrEqual (c->name, BAD_CAST "property") && is_simple_property (c)) {
      g_ptr_array_add (node->props, parse_property (c));
    } else if (xmlStrEqual (c->name, BAD_CAST "signal")) {
      g_ptr_array_add (node->signals, parse_signal (c));
    } else if (xmlStrEqual (c->name, BAD_CAST "layout")) {
      continue; /* wird vom Elternteil in parse_child gelesen */
    } else if (xmlStrEqual (c->name, BAD_CAST "child")) {
      UiChild *child = parse_child (doc, c, error);

      if (child != NULL) {
        g_ptr_array_add (node->children, child);
      } else if (*error != NULL) {
        uinode_free (node);
        return NULL;
      } else {
        g_ptr_array_add (node->extras, xml_raw (doc, c));
      }
    } else {
      g_ptr_array_add (node->extras, xml_raw (doc, c));
    }
  }

  return node;
}

UiDoc *
uidoc_parse_string (const char *xml, gssize length, GError **error)
{
  GError *local_error = NULL;
  xmlDoc *xdoc;
  xmlNode *root;
  UiDoc *doc;

  if (error == NULL)
    error = &local_error;
  if (length < 0)
    length = strlen (xml);

  xdoc = xmlReadMemory (xml, (int) length, NULL, "UTF-8", XML_PARSE_NONET | XML_PARSE_NOWARNING | XML_PARSE_NOERROR);
  if (xdoc == NULL) {
    const xmlError *xerr = xmlGetLastError ();
    g_autofree char *message = g_strdup (xerr != NULL && xerr->message != NULL ? xerr->message : "");

    g_set_error (error, UITREE_ERROR, 0, "XML ist fehlerhaft: %s", g_strstrip (message));
    return NULL;
  }

  root = xmlDocGetRootElement (xdoc);
  if (root == NULL || !xmlStrEqual (root->name, BAD_CAST "interface")) {
    g_set_error (error, UITREE_ERROR, 0, "Wurzelelement muss <interface> sein");
    xmlFreeDoc (xdoc);
    return NULL;
  }

  doc = uidoc_new ();
  for (xmlNode *c = root->children; c; c = c->next) {
    if (c->type != XML_ELEMENT_NODE)
      continue;

    if (xmlStrEqual (c->name, BAD_CAST "object")) {
      UiNode *node = parse_object (xdoc, c, error);

      if (node == NULL) {
        uidoc_free (doc);
        xmlFreeDoc (xdoc);
        g_clear_error (&local_error);
        return NULL;
      }
      g_ptr_array_add (doc->objects, node);
    } else if (!xmlStrEqual (c->name, BAD_CAST "requires")) {
      g_ptr_array_add (doc->extras, xml_raw (xdoc, c));
    }
  }

  xmlFreeDoc (xdoc);
  return doc;
}

UiDoc *
uidoc_parse_file (const char *path, GError **error)
{
  g_autofree char *contents = NULL;
  gsize length;

  if (!g_file_get_contents (path, &contents, &length, error))
    return NULL;
  return uidoc_parse_string (contents, (gssize) length, error);
}

/* ---------- Schreiben ---------- */

static void
append_indent (GString *s, int depth)
{
  for (int i = 0; i < depth * 2; i++)
    g_string_append_c (s, ' ');
}

static void
append_escaped (GString *s, const char *text)
{
  char *escaped = g_markup_escape_text (text, -1);

  g_string_append (s, escaped);
  g_free (escaped);
}

static void
append_attr (GString *s, const char *name, const char *value)
{
  g_string_append_printf (s, " %s=\"", name);
  append_escaped (s, value);
  g_string_append_c (s, '"');
}

static void
write_props (GString *s, GPtrArray *props, int depth)
{
  for (guint i = 0; i < props->len; i++) {
    UiProp *prop = g_ptr_array_index (props, i);

    if (prop->name[0] == '\0')
      continue;

    append_indent (s, depth);
    g_string_append (s, "<property");
    append_attr (s, "name", prop->name);
    if (prop->translatable)
      append_attr (s, "translatable", "yes");
    g_string_append_c (s, '>');
    append_escaped (s, prop->value);
    g_string_append (s, "</property>\n");
  }
}

static void
write_signals (GString *s, GPtrArray *signals, int depth)
{
  for (guint i = 0; i < signals->len; i++) {
    UiSignal *signal = g_ptr_array_index (signals, i);

    if (signal->name[0] == '\0' || signal->handler[0] == '\0')
      continue;

    append_indent (s, depth);
    g_string_append (s, "<signal");
    append_attr (s, "name", signal->name);
    append_attr (s, "handler", signal->handler);
    if (signal->object != NULL)
      append_attr (s, "object", signal->object);
    if (signal->swapped)
      append_attr (s, "swapped", "yes");
    if (signal->after)
      append_attr (s, "after", "yes");
    g_string_append (s, "/>\n");
  }
}

static void
write_extras (GString *s, GPtrArray *extras, int depth)
{
  for (guint i = 0; i < extras->len; i++) {
    append_indent (s, depth);
    g_string_append (s, g_ptr_array_index (extras, i));
    g_string_append_c (s, '\n');
  }
}

static void
write_object (GString *s, const UiNode *node, int depth, GPtrArray *layout, gboolean with_signals)
{
  append_indent (s, depth);
  g_string_append (s, "<object");
  append_attr (s, "class", node->class_name);
  if (node->id != NULL && node->id[0] != '\0')
    append_attr (s, "id", node->id);
  g_string_append (s, ">\n");

  write_props (s, node->props, depth + 1);
  if (with_signals)
    write_signals (s, node->signals, depth + 1);

  for (guint i = 0; i < node->children->len; i++) {
    UiChild *child = g_ptr_array_index (node->children, i);

    append_indent (s, depth + 1);
    g_string_append (s, "<child");
    if (child->type != NULL && child->type[0] != '\0')
      append_attr (s, "type", child->type);
    g_string_append (s, ">\n");
    write_object (s, child->node, depth + 2, child->props, with_signals);
    append_indent (s, depth + 1);
    g_string_append (s, "</child>\n");
  }

  write_extras (s, node->extras, depth + 1);

  if (layout != NULL && layout->len > 0) {
    append_indent (s, depth + 1);
    g_string_append (s, "<layout>\n");
    write_props (s, layout, depth + 2);
    append_indent (s, depth + 1);
    g_string_append (s, "</layout>\n");
  }

  append_indent (s, depth);
  g_string_append (s, "</object>\n");
}

static GString *
begin_interface (void)
{
  return g_string_new ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                       "<interface>\n"
                       "  <requires lib=\"gtk\" version=\"4.0\"/>\n");
}

char *
uidoc_to_string (const UiDoc *doc, gboolean with_signals)
{
  GString *s = begin_interface ();

  for (guint i = 0; i < doc->objects->len; i++)
    write_object (s, g_ptr_array_index (doc->objects, i), 1, NULL, with_signals);
  write_extras (s, doc->extras, 1);

  g_string_append (s, "</interface>\n");
  return g_string_free (s, FALSE);
}

char *
uinode_to_xml (const UiNode *node, gboolean with_signals)
{
  GString *s = begin_interface ();

  write_object (s, node, 1, NULL, with_signals);
  g_string_append (s, "</interface>\n");
  return g_string_free (s, FALSE);
}

gboolean
uidoc_save (const UiDoc *doc, const char *path, GError **error)
{
  g_autofree char *xml = uidoc_to_string (doc, TRUE);

  return g_file_set_contents (path, xml, -1, error);
}

/* ---------- Abfragen ---------- */

static void
collect_nodes (UiNode *node, GPtrArray *out)
{
  g_ptr_array_add (out, node);
  for (guint i = 0; i < node->children->len; i++) {
    UiChild *child = g_ptr_array_index (node->children, i);
    collect_nodes (child->node, out);
  }
}

GPtrArray *
uidoc_all_nodes (const UiDoc *doc)
{
  GPtrArray *out = g_ptr_array_new ();

  for (guint i = 0; i < doc->objects->len; i++)
    collect_nodes (g_ptr_array_index (doc->objects, i), out);
  return out;
}

UiNode *
uidoc_find_id (const UiDoc *doc, const char *id)
{
  g_autoptr (GPtrArray) nodes = uidoc_all_nodes (doc);

  for (guint i = 0; i < nodes->len; i++) {
    UiNode *node = g_ptr_array_index (nodes, i);

    if (node->id != NULL && g_str_equal (node->id, id))
      return node;
  }
  return NULL;
}

gboolean
uidoc_has_id (const UiDoc *doc, const char *id)
{
  return uidoc_find_id (doc, id) != NULL;
}

char *
uidoc_unique_id (const UiDoc *doc, const char *base)
{
  if (!uidoc_has_id (doc, base))
    return g_strdup (base);

  for (int n = 1;; n++) {
    char *id = g_strdup_printf ("%s_%d", base, n);

    if (!uidoc_has_id (doc, id))
      return id;
    g_free (id);
  }
}

void
uidoc_assign_ids (UiDoc *doc)
{
  g_autoptr (GPtrArray) nodes = uidoc_all_nodes (doc);

  for (guint i = 0; i < nodes->len; i++) {
    UiNode *node = g_ptr_array_index (nodes, i);
    g_autofree char *base = NULL;

    if (node->id != NULL && node->id[0] != '\0')
      continue;

    base = g_ascii_strdown (g_str_has_prefix (node->class_name, "Gtk")
                              ? node->class_name + 3
                              : node->class_name, -1);
    g_free (node->id);
    node->id = uidoc_unique_id (doc, base);
  }
}

static UiChild *
find_link_in (UiNode *parent, const UiNode *node, UiNode **out_parent)
{
  for (guint i = 0; i < parent->children->len; i++) {
    UiChild *child = g_ptr_array_index (parent->children, i);
    UiChild *found;

    if (child->node == node) {
      *out_parent = parent;
      return child;
    }
    found = find_link_in (child->node, node, out_parent);
    if (found != NULL)
      return found;
  }
  return NULL;
}

UiChild *
uidoc_find_link (const UiDoc *doc, const UiNode *node, UiNode **parent)
{
  UiNode *dummy = NULL;

  if (parent == NULL)
    parent = &dummy;
  *parent = NULL;

  for (guint i = 0; i < doc->objects->len; i++) {
    UiChild *found = find_link_in (g_ptr_array_index (doc->objects, i), node, parent);

    if (found != NULL)
      return found;
  }
  return NULL;
}

UiNode *
uidoc_detach_node (UiDoc *doc, UiNode *node)
{
  UiNode *parent = NULL;
  UiChild *link;

  for (guint i = 0; i < doc->objects->len; i++) {
    if (g_ptr_array_index (doc->objects, i) == node) {
      g_ptr_array_steal_index (doc->objects, i);
      return node;
    }
  }

  link = uidoc_find_link (doc, node, &parent);
  if (link == NULL)
    return NULL;

  /* Nur die Verbindung lösen, den Knoten nicht freigeben */
  link->node = NULL;
  g_ptr_array_remove (parent->children, link);
  return node;
}

gboolean
uidoc_remove_node (UiDoc *doc, UiNode *node)
{
  if (uidoc_detach_node (doc, node) == NULL)
    return FALSE;

  uinode_free (node);
  return TRUE;
}

gboolean
ui_is_c_identifier (const char *name)
{
  static const char *const keywords[] = {
    "auto", "bool", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "false", "float", "for", "goto", "if",
    "inline", "int", "long", "register", "restrict", "return", "short", "signed",
    "sizeof", "static", "struct", "switch", "true", "typedef", "union", "unsigned",
    "void", "volatile", "while", "NULL", NULL
  };

  if (name == NULL || name[0] == '\0' || g_ascii_isdigit (name[0]))
    return FALSE;

  for (const char *p = name; *p; p++) {
    if (!g_ascii_isalnum (*p) && *p != '_')
      return FALSE;
  }

  for (const char *const *k = keywords; *k; k++) {
    if (g_str_equal (name, *k))
      return FALSE;
  }
  return TRUE;
}
