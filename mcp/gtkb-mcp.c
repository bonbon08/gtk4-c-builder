/*
 * gtkb-mcp – MCP-Server (Model Context Protocol) für GTK-4-Oberflächen
 *
 * Ein KI-Assistent kann damit .ui-Dateien anlegen und bearbeiten,
 * Signale verbinden und den C-Code erzeugen lassen. Kommunikation:
 * JSON-RPC 2.0, eine Nachricht pro Zeile über stdin/stdout.
 *
 * Alle Werkzeuge arbeiten direkt auf der angegebenen .ui-Datei: laden,
 * ändern, speichern. Es gibt keinen Zustand im Server.
 */

#include <stdio.h>
#include <string.h>
#include <glib.h>
#include <json-glib/json-glib.h>

#include "uitree.h"
#include "catalog.h"
#include "edit.h"
#include "codegen.h"
#include "gtkintro.h"

#define SERVER_NAME "gtkb-mcp"
#define SERVER_VERSION "0.2.0"
#define MCP_ERROR (g_quark_from_static_string ("gtkb-mcp-error"))

static const char *const PROTOCOL_VERSIONS[] = { "2025-06-18", "2025-03-26", "2024-11-05", NULL };

static const char *INSTRUCTIONS =
  "Mit diesen Werkzeugen baust du GTK-4-Oberflächen als GtkBuilder-.ui-Dateien und erzeugst "
  "daraus C-Code. Typischer Ablauf: create_ui → add_widget (mehrfach) → connect_signal → "
  "generate_code. Fenster nehmen beliebig viele Elemente auf (es wird automatisch eine Box "
  "angelegt). Mit show_ui siehst du den aktuellen Aufbau. list_widget_types zeigt alle "
  "Elemente, describe_widget ihre Eigenschaften und Signale. Die erzeugten Handler bekommen "
  "die UI-Struktur als letztes Argument.";

/* Werkzeugbeschreibungen (JSON Schema der Argumente) */
static const char *TOOLS_JSON =
"["
"{\"name\":\"list_widget_types\","
" \"description\":\"Listet alle Elemente, die der Builder kennt, mit Klassenname, Anzeigename und ob sie Kinder aufnehmen.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{}}},"

"{\"name\":\"describe_widget\","
" \"description\":\"Zeigt Standard-Eigenschaften (Typ, Standardwert, erlaubte Werte), Layout-Eigenschaften und alle Signale einer GTK-Klasse. Mit 'signal' auch die C-Signatur dieses Signals.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"class\":{\"type\":\"string\",\"description\":\"GTK-Klasse, z. B. GtkButton\"},"
"   \"signal\":{\"type\":\"string\",\"description\":\"Optional: Signalname für die Signatur\"}},"
"  \"required\":[\"class\"]}},"

"{\"name\":\"create_ui\","
" \"description\":\"Legt eine neue .ui-Datei mit einem leeren Fenster an.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\",\"description\":\"Pfad der .ui-Datei\"},"
"   \"window_id\":{\"type\":\"string\",\"description\":\"ID des Fensters (Standard: main_window)\"},"
"   \"title\":{\"type\":\"string\"},"
"   \"width\":{\"type\":\"integer\"},"
"   \"height\":{\"type\":\"integer\"},"
"   \"overwrite\":{\"type\":\"boolean\",\"description\":\"Vorhandene Datei überschreiben\"}},"
"  \"required\":[\"file\"]}},"

"{\"name\":\"show_ui\","
" \"description\":\"Zeigt den Aufbau der Oberfläche als Baum (IDs, Eigenschaften, Signale) oder als XML.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"format\":{\"type\":\"string\",\"enum\":[\"tree\",\"xml\"]}},"
"  \"required\":[\"file\"]}},"

"{\"name\":\"add_widget\","
" \"description\":\"Fügt ein Element ein. Ohne 'parent' landet es im Fenster. Gibt die ID des neuen Elements zurück.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"class\":{\"type\":\"string\",\"description\":\"GTK-Klasse, z. B. GtkButton\"},"
"   \"parent\":{\"type\":\"string\",\"description\":\"ID des Containers (Box, Gitter, Fenster, …)\"},"
"   \"id\":{\"type\":\"string\",\"description\":\"Gewünschte ID (C-Bezeichner); sonst automatisch\"},"
"   \"position\":{\"type\":\"integer\",\"description\":\"Einfügeposition im Container, Standard: am Ende\"},"
"   \"properties\":{\"type\":\"object\",\"description\":\"GTK-Eigenschaften, z. B. {\\\"label\\\":\\\"OK\\\",\\\"hexpand\\\":true}\"},"
"   \"layout\":{\"type\":\"object\",\"description\":\"Layout im Gitter: row, column, row-span, column-span\"}},"
"  \"required\":[\"file\",\"class\"]}},"

"{\"name\":\"update_widget\","
" \"description\":\"Ändert Eigenschaften, Layout oder die ID eines Elements. Ein Wert null entfernt die Eigenschaft.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"id\":{\"type\":\"string\"},"
"   \"properties\":{\"type\":\"object\"},"
"   \"layout\":{\"type\":\"object\"},"
"   \"new_id\":{\"type\":\"string\"}},"
"  \"required\":[\"file\",\"id\"]}},"

"{\"name\":\"remove_widget\","
" \"description\":\"Entfernt ein Element mit allen Kindern.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"id\":{\"type\":\"string\"}},"
"  \"required\":[\"file\",\"id\"]}},"

"{\"name\":\"move_widget\","
" \"description\":\"Verschiebt ein Element in einen anderen Container oder an eine andere Position.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"id\":{\"type\":\"string\"},"
"   \"parent\":{\"type\":\"string\"},"
"   \"position\":{\"type\":\"integer\"}},"
"  \"required\":[\"file\",\"id\",\"parent\"]}},"

"{\"name\":\"connect_signal\","
" \"description\":\"Verbindet ein Signal mit einer Handler-Funktion und gibt den C-Prototyp zurück, den du implementieren musst.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"id\":{\"type\":\"string\"},"
"   \"signal\":{\"type\":\"string\",\"description\":\"z. B. clicked, toggled, changed, notify::active\"},"
"   \"handler\":{\"type\":\"string\",\"description\":\"Name der C-Funktion\"},"
"   \"swapped\":{\"type\":\"boolean\"},"
"   \"after\":{\"type\":\"boolean\"}},"
"  \"required\":[\"file\",\"id\",\"signal\",\"handler\"]}},"

"{\"name\":\"disconnect_signal\","
" \"description\":\"Entfernt Signalverbindungen eines Elements (alle, oder nur ein Signal/Handler).\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"id\":{\"type\":\"string\"},"
"   \"signal\":{\"type\":\"string\"},"
"   \"handler\":{\"type\":\"string\"}},"
"  \"required\":[\"file\",\"id\"]}},"

"{\"name\":\"validate_ui\","
" \"description\":\"Prüft die Oberfläche: IDs, Klassen, Eigenschaften und Signale. Gibt Probleme aus.\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"}},"
"  \"required\":[\"file\"]}},"

"{\"name\":\"generate_code\","
" \"description\":\"Erzeugt PRÄFIX.h und PRÄFIX.c. Gibt den Header zurück (Struktur, Funktionen, Handler-Prototypen).\","
" \"inputSchema\":{\"type\":\"object\",\"properties\":{"
"   \"file\":{\"type\":\"string\"},"
"   \"output_dir\":{\"type\":\"string\",\"description\":\"Standard: Ordner der .ui-Datei\"},"
"   \"prefix\":{\"type\":\"string\",\"description\":\"Standard: aus dem Dateinamen\"},"
"   \"type_name\":{\"type\":\"string\",\"description\":\"Standard: aus dem Präfix\"}},"
"  \"required\":[\"file\"]}}"
"]";

/* ---------- Hilfsfunktionen ---------- */

static const char *
arg_string (JsonObject *args, const char *name)
{
  JsonNode *node = json_object_get_member (args, name);

  if (node == NULL || !JSON_NODE_HOLDS_VALUE (node) || json_node_get_value_type (node) != G_TYPE_STRING)
    return NULL;
  return json_node_get_string (node);
}

static const char *
require_string (JsonObject *args, const char *name, GError **error)
{
  const char *value = arg_string (args, name);

  if (value == NULL || value[0] == '\0')
    g_set_error (error, MCP_ERROR, 0, "Argument '%s' fehlt", name);
  return value != NULL && value[0] != '\0' ? value : NULL;
}

static gboolean
arg_int (JsonObject *args, const char *name, gint64 *out)
{
  JsonNode *node = json_object_get_member (args, name);

  if (node == NULL || !JSON_NODE_HOLDS_VALUE (node))
    return FALSE;
  if (json_node_get_value_type (node) == G_TYPE_INT64) {
    *out = json_node_get_int (node);
    return TRUE;
  }
  if (json_node_get_value_type (node) == G_TYPE_DOUBLE) {
    *out = (gint64) json_node_get_double (node);
    return TRUE;
  }
  return FALSE;
}

static gboolean
arg_bool (JsonObject *args, const char *name)
{
  JsonNode *node = json_object_get_member (args, name);

  return node != NULL && JSON_NODE_HOLDS_VALUE (node)
         && json_node_get_value_type (node) == G_TYPE_BOOLEAN && json_node_get_boolean (node);
}

static JsonObject *
arg_object (JsonObject *args, const char *name)
{
  JsonNode *node = json_object_get_member (args, name);

  return node != NULL && JSON_NODE_HOLDS_OBJECT (node) ? json_node_get_object (node) : NULL;
}

/* JSON-Wert -> Text für die .ui-Datei; NULL bei null */
static char *
json_value_text (JsonNode *node, GError **error)
{
  if (JSON_NODE_HOLDS_NULL (node))
    return NULL;
  if (!JSON_NODE_HOLDS_VALUE (node)) {
    g_set_error (error, MCP_ERROR, 0, "Eigenschaftswerte müssen Text, Zahl oder Wahrheitswert sein");
    return NULL;
  }

  switch (json_node_get_value_type (node)) {
    case G_TYPE_BOOLEAN:
      return g_strdup (json_node_get_boolean (node) ? "true" : "false");
    case G_TYPE_INT64:
      return g_strdup_printf ("%" G_GINT64_FORMAT, json_node_get_int (node));
    case G_TYPE_DOUBLE: {
      char buffer[G_ASCII_DTOSTR_BUF_SIZE];
      return g_strdup (g_ascii_dtostr (buffer, sizeof buffer, json_node_get_double (node)));
    }
    default:
      return g_strdup (json_node_get_string (node));
  }
}

static UiDoc *
load_doc (const char *file, GError **error)
{
  if (!g_file_test (file, G_FILE_TEST_EXISTS)) {
    g_set_error (error, MCP_ERROR, 0, "Datei '%s' gibt es nicht – zuerst create_ui aufrufen", file);
    return NULL;
  }
  return uidoc_parse_file (file, error);
}

static UiNode *
find_node (UiDoc *doc, const char *id, GError **error)
{
  UiNode *node = uidoc_find_id (doc, id);

  if (node == NULL)
    g_set_error (error, MCP_ERROR, 0, "Kein Element mit ID '%s' – show_ui zeigt alle IDs", id);
  return node;
}

static char *
type_name_for_file (const char *file)
{
  g_autofree char *base = g_path_get_basename (file);
  g_autofree char *prefix = codegen_default_prefix (base);

  return codegen_default_type (prefix);
}

/* Eigenschaften aus einem JSON-Objekt setzen (null entfernt), mit Prüfung gegen GTK */
static gboolean
apply_properties (UiNode *node, JsonObject *props, GError **error)
{
  g_autoptr (GList) names = props != NULL ? json_object_get_members (props) : NULL;

  for (GList *l = names; l != NULL; l = l->next) {
    const char *name = l->data;
    g_autofree char *value = NULL;
    GError *local = NULL;

    if (!gtkintro_property_type (node->class_name, name, NULL)) {
      g_set_error (error, MCP_ERROR, 0, "%s hat keine Eigenschaft '%s'", node->class_name, name);
      return FALSE;
    }

    value = json_value_text (json_object_get_member (props, name), &local);
    if (local != NULL) {
      g_propagate_error (error, local);
      return FALSE;
    }

    if (value == NULL)
      uiprop_remove (node->props, name);
    else
      uiprop_set (node->props, name, value);
  }
  return TRUE;
}

static gboolean
apply_layout (UiDoc *doc, UiNode *node, JsonObject *layout, GError **error)
{
  g_autoptr (GList) names = layout != NULL ? json_object_get_members (layout) : NULL;
  g_autoptr (GPtrArray) specs = NULL;
  UiNode *parent = NULL;
  UiChild *link;

  if (names == NULL)
    return TRUE;

  link = uidoc_find_link (doc, node, &parent);
  if (link == NULL) {
    g_set_error (error, MCP_ERROR, 0, "'%s' hat keinen Container für Layout-Angaben", node->id);
    return FALSE;
  }

  specs = catalog_child_specs (parent->class_name);
  for (GList *l = names; l != NULL; l = l->next) {
    const char *name = l->data;
    g_autofree char *value = NULL;
    gboolean known = FALSE;
    GError *local = NULL;

    for (guint i = 0; i < specs->len && !known; i++)
      known = g_str_equal (((const PropSpec *) g_ptr_array_index (specs, i))->name, name);
    if (!known) {
      g_set_error (error, MCP_ERROR, 0, "Layout-Angabe '%s' gibt es in %s nicht", name, parent->class_name);
      return FALSE;
    }

    value = json_value_text (json_object_get_member (layout, name), &local);
    if (local != NULL) {
      g_propagate_error (error, local);
      return FALSE;
    }
    if (value == NULL)
      uiprop_remove (link->props, name);
    else
      uiprop_set (link->props, name, value);
  }
  return TRUE;
}

/* ---------- Baumansicht ---------- */

static void
append_props_inline (GString *s, GPtrArray *props)
{
  for (guint i = 0; i < props->len; i++) {
    UiProp *prop = g_ptr_array_index (props, i);
    g_string_append_printf (s, "%s%s=\"%s\"", i == 0 ? "" : ", ", prop->name, prop->value);
  }
}

static void
outline_node (GString *s, UiNode *node, UiChild *link, int depth)
{
  for (int i = 0; i < depth; i++)
    g_string_append (s, "  ");
  g_string_append_printf (s, "- %s #%s", node->class_name, node->id != NULL ? node->id : "(ohne ID)");

  if (node->props->len > 0) {
    g_string_append (s, " (");
    append_props_inline (s, node->props);
    g_string_append (s, ")");
  }
  if (link != NULL && link->props->len > 0) {
    g_string_append (s, " [");
    append_props_inline (s, link->props);
    g_string_append (s, "]");
  }
  for (guint i = 0; i < node->signals->len; i++) {
    UiSignal *signal = g_ptr_array_index (node->signals, i);
    g_string_append_printf (s, " {%s → %s}", signal->name, signal->handler);
  }
  if (node->extras->len > 0)
    g_string_append_printf (s, " <+%u XML>", node->extras->len);
  g_string_append_c (s, '\n');

  for (guint i = 0; i < node->children->len; i++) {
    UiChild *child = g_ptr_array_index (node->children, i);
    outline_node (s, child->node, child, depth + 1);
  }
}

static void
append_outline (GString *s, UiDoc *doc)
{
  if (doc->objects->len == 0)
    g_string_append (s, "(leer)\n");
  for (guint i = 0; i < doc->objects->len; i++)
    outline_node (s, g_ptr_array_index (doc->objects, i), NULL, 0);
}

/* ---------- Werkzeuge ---------- */

typedef gboolean (*ToolFunc) (JsonObject *args, GString *out, GError **error);

static gboolean
tool_list_widget_types (JsonObject *args, GString *out, GError **error)
{
  g_string_append (out, "Elemente (Klasse – Name – Container):\n");
  for (const ClassInfo *info = catalog_classes (); info->class_name != NULL; info++) {
    const char *kind = !info->container ? "nein"
                       : info->max_children == 1 ? "ja, ein Kind (bekommt automatisch eine Box)"
                       : "ja, beliebig viele Kinder";
    g_string_append_printf (out, "- %s – %s – %s\n", info->class_name, info->label, kind);
  }
  g_string_append (out, "\nAndere GTK-4-Klassen (z. B. GtkSpinButton) lassen sich mit add_widget ebenfalls "
                        "einfügen, haben aber keine vorbereiteten Standardwerte.\n");
  return TRUE;
}

static gboolean
tool_describe_widget (JsonObject *args, GString *out, GError **error)
{
  const char *class_name = require_string (args, "class", error);
  const char *signal = arg_string (args, "signal");
  g_autoptr (GPtrArray) specs = NULL;
  g_autoptr (GPtrArray) child_specs = NULL;
  g_autoptr (GPtrArray) signals = NULL;
  const ClassInfo *info;

  if (class_name == NULL)
    return FALSE;
  if (!gtkintro_class_exists (class_name)) {
    g_set_error (error, MCP_ERROR, 0, "Unbekannte GTK-Klasse '%s'", class_name);
    return FALSE;
  }

  info = catalog_class (class_name);
  g_string_append_printf (out, "%s%s%s%s\n", class_name,
                          info != NULL ? " – " : "", info != NULL ? info->label : "",
                          info != NULL && info->container ? " (Container)" : "");

  if (signal != NULL) {
    g_autofree char *signature = gtkintro_signal_signature (class_name, signal, error);

    if (signature == NULL)
      return FALSE;
    g_string_append_printf (out, "\nSignal %s: %s\n", signal, signature);
    g_string_append (out, "Mit connect_signal verbunden bekommt der Handler statt user_data die UI-Struktur.\n");
    return TRUE;
  }

  specs = catalog_prop_specs (class_name);
  g_string_append (out, "\nStandard-Eigenschaften (name: Typ = Standard):\n");
  for (guint i = 0; i < specs->len; i++) {
    const PropSpec *spec = g_ptr_array_index (specs, i);

    g_string_append_printf (out, "- %s: %s = \"%s\"", spec->name, catalog_prop_type_name (spec->type), spec->def);
    if (spec->choices != NULL) {
      g_autofree char *choices = g_strjoinv ("|", (char **) spec->choices);
      g_string_append_printf (out, " [%s]", choices);
    } else if (spec->type == PROP_INT || spec->type == PROP_DOUBLE) {
      g_string_append_printf (out, " (%g bis %g)", spec->min, spec->max);
    }
    g_string_append_printf (out, " – %s\n", spec->label);
  }
  g_string_append (out, "Weitere GTK-Eigenschaften der Klasse sind ebenfalls erlaubt.\n");

  child_specs = catalog_child_specs (class_name);
  if (child_specs->len > 0) {
    g_string_append (out, "\nLayout-Angaben für Kinder (add_widget/update_widget: layout):\n");
    for (guint i = 0; i < child_specs->len; i++) {
      const PropSpec *spec = g_ptr_array_index (child_specs, i);
      g_string_append_printf (out, "- %s: int = %s – %s\n", spec->name, spec->def, spec->label);
    }
  }

  signals = gtkintro_list_signals (class_name);
  g_string_append (out, "\nSignale: ");
  for (guint i = 0; i < signals->len; i++)
    g_string_append_printf (out, "%s%s", i == 0 ? "" : ", ", (char *) g_ptr_array_index (signals, i));
  g_string_append (out, "\nSignatur eines Signals: describe_widget mit 'signal'.\n");
  return TRUE;
}

static gboolean
tool_create_ui (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *window_id = arg_string (args, "window_id");
  const char *title = arg_string (args, "title");
  g_autoptr (GError) local = NULL;
  gint64 width = 400, height = 300;
  UiDoc *doc;
  UiNode *window;
  gboolean ok;

  if (file == NULL)
    return FALSE;
  if (g_file_test (file, G_FILE_TEST_EXISTS) && !arg_bool (args, "overwrite")) {
    g_set_error (error, MCP_ERROR, 0, "'%s' gibt es schon – overwrite: true zum Überschreiben", file);
    return FALSE;
  }
  if (window_id != NULL && !ui_is_c_identifier (window_id)) {
    g_set_error (error, MCP_ERROR, 0, "'%s' ist kein gültiger C-Bezeichner", window_id);
    return FALSE;
  }

  arg_int (args, "width", &width);
  arg_int (args, "height", &height);

  doc = uidoc_new ();
  window = catalog_create_node (doc, "GtkWindow");
  g_free (window->id);
  window->id = g_strdup (window_id != NULL ? window_id : "main_window");
  if (title != NULL)
    uiprop_set (window->props, "title", title);
  {
    g_autofree char *w = g_strdup_printf ("%" G_GINT64_FORMAT, width);
    g_autofree char *h = g_strdup_printf ("%" G_GINT64_FORMAT, height);
    uiprop_set (window->props, "default-width", w);
    uiprop_set (window->props, "default-height", h);
  }
  g_ptr_array_add (doc->objects, window);

  ok = uidoc_save (doc, file, error);
  if (ok) {
    g_string_append_printf (out, "%s angelegt.\n\n", file);
    append_outline (out, doc);
  }
  uidoc_free (doc);
  return ok;
}

static gboolean
tool_show_ui (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *format = arg_string (args, "format");
  UiDoc *doc;

  if (file == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  if (format != NULL && g_str_equal (format, "xml")) {
    g_autofree char *xml = uidoc_to_string (doc, TRUE);
    g_string_append (out, xml);
  } else {
    append_outline (out, doc);
  }
  uidoc_free (doc);
  return TRUE;
}

static gboolean
tool_add_widget (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *class_name = file != NULL ? require_string (args, "class", error) : NULL;
  const char *parent_id = arg_string (args, "parent");
  const char *id = arg_string (args, "id");
  const char *message = NULL;
  gint64 position = -1;
  UiDoc *doc = NULL;
  UiNode *node = NULL, *target = NULL;
  gboolean ok = FALSE;

  if (class_name == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  if (!gtkintro_class_exists (class_name)) {
    g_set_error (error, MCP_ERROR, 0, "Unbekannte GTK-Klasse '%s' – list_widget_types zeigt die Elemente", class_name);
    goto out;
  }
  if (id != NULL && (!ui_is_c_identifier (id) || uidoc_has_id (doc, id))) {
    g_set_error (error, MCP_ERROR, 0, "ID '%s' ist ungültig oder schon vergeben", id);
    goto out;
  }

  node = catalog_create_node (doc, class_name);
  if (id != NULL) {
    g_free (node->id);
    node->id = g_strdup (id);
  }
  if (!apply_properties (node, arg_object (args, "properties"), error))
    goto out;

  if (!g_str_equal (class_name, "GtkWindow")) {
    UiNode *parent = parent_id != NULL ? find_node (doc, parent_id, error) : uiedit_root (doc);

    if (parent_id != NULL && parent == NULL)
      goto out;
    if (parent != NULL && !catalog_is_container (parent->class_name)) {
      g_set_error (error, MCP_ERROR, 0, "'%s' (%s) kann keine Kinder aufnehmen", parent->id, parent->class_name);
      goto out;
    }
    target = uiedit_container_for (doc, parent);
  }

  arg_int (args, "position", &position);
  if (!uiedit_place (doc, node, target, (int) position, FALSE, &message)) {
    g_set_error (error, MCP_ERROR, 0, "%s", message);
    goto out;
  }

  {
    UiNode *placed = node;
    node = NULL; /* gehört jetzt dem Dokument */
    if (!apply_layout (doc, placed, arg_object (args, "layout"), error) || !uidoc_save (doc, file, error))
      goto out;
    g_string_append_printf (out, "%s #%s eingefügt.\n\n", class_name, placed->id);
  }
  append_outline (out, doc);
  ok = TRUE;

out:
  uinode_free (node);
  uidoc_free (doc);
  return ok;
}

static gboolean
tool_update_widget (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *id = file != NULL ? require_string (args, "id", error) : NULL;
  const char *new_id = arg_string (args, "new_id");
  UiDoc *doc;
  UiNode *node;
  gboolean ok = FALSE;

  if (id == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  node = find_node (doc, id, error);
  if (node == NULL)
    goto out;

  if (new_id != NULL && !g_str_equal (new_id, id)) {
    if (!ui_is_c_identifier (new_id) || uidoc_has_id (doc, new_id)) {
      g_set_error (error, MCP_ERROR, 0, "ID '%s' ist ungültig oder schon vergeben", new_id);
      goto out;
    }
    g_free (node->id);
    node->id = g_strdup (new_id);
  }

  if (!apply_properties (node, arg_object (args, "properties"), error)
      || !apply_layout (doc, node, arg_object (args, "layout"), error)
      || !uidoc_save (doc, file, error))
    goto out;

  g_string_append_printf (out, "#%s geändert.\n\n", node->id);
  append_outline (out, doc);
  ok = TRUE;

out:
  uidoc_free (doc);
  return ok;
}

static gboolean
tool_remove_widget (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *id = file != NULL ? require_string (args, "id", error) : NULL;
  UiDoc *doc;
  UiNode *node;
  gboolean ok = FALSE;

  if (id == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  node = find_node (doc, id, error);
  if (node != NULL && uidoc_remove_node (doc, node) && uidoc_save (doc, file, error)) {
    g_string_append_printf (out, "#%s entfernt.\n\n", id);
    append_outline (out, doc);
    ok = TRUE;
  }

  uidoc_free (doc);
  return ok;
}

static gboolean
tool_move_widget (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *id = file != NULL ? require_string (args, "id", error) : NULL;
  const char *parent_id = id != NULL ? require_string (args, "parent", error) : NULL;
  const char *message = NULL;
  gint64 position = -1;
  UiDoc *doc;
  UiNode *node, *parent;
  gboolean ok = FALSE;

  if (parent_id == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  node = find_node (doc, id, error);
  parent = node != NULL ? find_node (doc, parent_id, error) : NULL;
  if (parent == NULL)
    goto out;
  if (!catalog_is_container (parent->class_name)) {
    g_set_error (error, MCP_ERROR, 0, "'%s' (%s) kann keine Kinder aufnehmen", parent_id, parent->class_name);
    goto out;
  }

  arg_int (args, "position", &position);
  if (!uiedit_place (doc, node, uiedit_container_for (doc, parent), (int) position, TRUE, &message)) {
    g_set_error (error, MCP_ERROR, 0, "%s", message);
    goto out;
  }
  if (!uidoc_save (doc, file, error))
    goto out;

  g_string_append_printf (out, "#%s verschoben.\n\n", id);
  append_outline (out, doc);
  ok = TRUE;

out:
  uidoc_free (doc);
  return ok;
}

static gboolean
tool_connect_signal (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *id = file != NULL ? require_string (args, "id", error) : NULL;
  const char *signal_name = id != NULL ? require_string (args, "signal", error) : NULL;
  const char *handler = signal_name != NULL ? require_string (args, "handler", error) : NULL;
  g_autofree char *type = NULL;
  g_autofree char *prototype = NULL;
  UiDoc *doc;
  UiNode *node;
  UiSignal *signal;
  gboolean ok = FALSE;

  if (handler == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  node = find_node (doc, id, error);
  if (node == NULL)
    goto out;
  if (!ui_is_c_identifier (handler)) {
    g_set_error (error, MCP_ERROR, 0, "Handler '%s' ist kein gültiger C-Bezeichner", handler);
    goto out;
  }

  type = type_name_for_file (file);
  prototype = gtkintro_handler_prototype (node->class_name, signal_name, arg_bool (args, "swapped"),
                                          type, handler, error);
  if (prototype == NULL)
    goto out;

  signal = uisignal_new (signal_name, handler);
  signal->swapped = arg_bool (args, "swapped");
  signal->after = arg_bool (args, "after");
  g_ptr_array_add (node->signals, signal);
  if (!uidoc_save (doc, file, error))
    goto out;

  g_string_append_printf (out, "%s von #%s ist mit %s verbunden.\n"
                               "Zu implementieren (nach generate_code im Header deklariert):\n\n%s\n{\n}\n",
                          signal_name, id, handler, prototype);
  ok = TRUE;

out:
  uidoc_free (doc);
  return ok;
}

static gboolean
tool_disconnect_signal (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *id = file != NULL ? require_string (args, "id", error) : NULL;
  const char *signal_name = arg_string (args, "signal");
  const char *handler = arg_string (args, "handler");
  guint removed = 0;
  UiDoc *doc;
  UiNode *node;
  gboolean ok = FALSE;

  if (id == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  node = find_node (doc, id, error);
  if (node == NULL)
    goto out;

  for (guint i = node->signals->len; i > 0; i--) {
    UiSignal *signal = g_ptr_array_index (node->signals, i - 1);

    if ((signal_name == NULL || g_str_equal (signal->name, signal_name))
        && (handler == NULL || g_str_equal (signal->handler, handler))) {
      g_ptr_array_remove_index (node->signals, i - 1);
      removed++;
    }
  }

  if (!uidoc_save (doc, file, error))
    goto out;
  g_string_append_printf (out, "%u Signalverbindung(en) von #%s entfernt.\n", removed, id);
  ok = TRUE;

out:
  uidoc_free (doc);
  return ok;
}

static gboolean
tool_validate_ui (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  g_autoptr (GPtrArray) nodes = NULL;
  g_autofree char *base = NULL;
  g_autofree char *prefix = NULL;
  g_autofree char *type = NULL;
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  g_autoptr (GError) codegen_error = NULL;
  CodegenOptions options = { 0 };
  guint problems = 0;
  UiDoc *doc;

  if (file == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  nodes = uidoc_all_nodes (doc);
  for (guint i = 0; i < nodes->len; i++) {
    UiNode *node = g_ptr_array_index (nodes, i);

    for (guint j = 0; j < node->props->len; j++) {
      UiProp *prop = g_ptr_array_index (node->props, j);

      if (gtkintro_class_exists (node->class_name)
          && !gtkintro_property_type (node->class_name, prop->name, NULL)) {
        g_string_append_printf (out, "- #%s: %s hat keine Eigenschaft '%s'\n",
                                node->id != NULL ? node->id : "?", node->class_name, prop->name);
        problems++;
      }
    }
  }

  base = g_path_get_basename (file);
  prefix = codegen_default_prefix (base);
  type = codegen_default_type (prefix);
  options.prefix = prefix;
  options.type_name = type;
  if (!codegen_generate (doc, &options, &header, &source, NULL, &codegen_error)) {
    g_string_append_printf (out, "- %s\n", codegen_error->message);
    problems++;
  }

  if (problems == 0)
    g_string_append (out, "Keine Probleme gefunden.\n");
  uidoc_free (doc);
  return TRUE;
}

static gboolean
tool_generate_code (JsonObject *args, GString *out, GError **error)
{
  const char *file = require_string (args, "file", error);
  const char *output_dir = arg_string (args, "output_dir");
  g_autofree char *dir = NULL;
  g_autofree char *base = NULL;
  g_autofree char *prefix = NULL;
  g_autofree char *type = NULL;
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  CodegenOptions options = { 0 };
  UiDoc *doc;
  gboolean ok = FALSE;

  if (file == NULL || (doc = load_doc (file, error)) == NULL)
    return FALSE;

  dir = output_dir != NULL ? g_strdup (output_dir) : g_path_get_dirname (file);
  base = g_path_get_basename (file);
  prefix = arg_string (args, "prefix") != NULL ? g_strdup (arg_string (args, "prefix"))
                                               : codegen_default_prefix (base);
  type = arg_string (args, "type_name") != NULL ? g_strdup (arg_string (args, "type_name"))
                                                : codegen_default_type (prefix);

  options.prefix = prefix;
  options.type_name = type;
  options.out_dir = dir;
  options.source_name = base;

  if (codegen_generate (doc, &options, &header, &source, NULL, error)
      && codegen_write (doc, &options, error)) {
    g_string_append_printf (out, "Erzeugt: %s/%s.h und %s/%s.c\n"
                                 "Benutzung: %s *ui = %s_new (); … %s_free (ui);\n\n"
                                 "Header %s.h:\n\n%s",
                            dir, prefix, dir, prefix, type, prefix, prefix, prefix, header);
    ok = TRUE;
  }

  uidoc_free (doc);
  return ok;
}

static const struct {
  const char *name;
  ToolFunc func;
} TOOLS[] = {
  { "list_widget_types", tool_list_widget_types },
  { "describe_widget",   tool_describe_widget },
  { "create_ui",         tool_create_ui },
  { "show_ui",           tool_show_ui },
  { "add_widget",        tool_add_widget },
  { "update_widget",     tool_update_widget },
  { "remove_widget",     tool_remove_widget },
  { "move_widget",       tool_move_widget },
  { "connect_signal",    tool_connect_signal },
  { "disconnect_signal", tool_disconnect_signal },
  { "validate_ui",       tool_validate_ui },
  { "generate_code",     tool_generate_code },
};

/* ---------- JSON-RPC ---------- */

static void
send_message (JsonObject *message)
{
  g_autoptr (JsonNode) root = json_node_new (JSON_NODE_OBJECT);
  g_autoptr (JsonGenerator) generator = json_generator_new ();
  g_autofree char *text = NULL;

  json_node_set_object (root, message);
  json_generator_set_root (generator, root);
  text = json_generator_to_data (generator, NULL);
  fputs (text, stdout);
  fputc ('\n', stdout);
  fflush (stdout);
}

static JsonObject *
new_response (JsonNode *id)
{
  JsonObject *response = json_object_new ();

  json_object_set_string_member (response, "jsonrpc", "2.0");
  json_object_set_member (response, "id", id != NULL ? json_node_copy (id) : json_node_new (JSON_NODE_NULL));
  return response;
}

static void
send_result (JsonNode *id, JsonObject *result)
{
  g_autoptr (JsonObject) response = new_response (id);

  json_object_set_object_member (response, "result", result);
  send_message (response);
}

static void
send_error (JsonNode *id, int code, const char *message)
{
  g_autoptr (JsonObject) response = new_response (id);
  JsonObject *error = json_object_new ();

  json_object_set_int_member (error, "code", code);
  json_object_set_string_member (error, "message", message);
  json_object_set_object_member (response, "error", error);
  send_message (response);
}

static JsonObject *
handle_initialize (JsonObject *params)
{
  JsonObject *result = json_object_new ();
  JsonObject *capabilities = json_object_new ();
  JsonObject *tools = json_object_new ();
  JsonObject *info = json_object_new ();
  const char *requested = params != NULL && json_object_has_member (params, "protocolVersion")
                          ? json_object_get_string_member (params, "protocolVersion") : NULL;
  const char *version = PROTOCOL_VERSIONS[0];

  for (const char *const *v = PROTOCOL_VERSIONS; requested != NULL && *v != NULL; v++) {
    if (g_str_equal (*v, requested))
      version = *v;
  }

  json_object_set_boolean_member (tools, "listChanged", FALSE);
  json_object_set_object_member (capabilities, "tools", tools);
  json_object_set_string_member (info, "name", SERVER_NAME);
  json_object_set_string_member (info, "version", SERVER_VERSION);

  json_object_set_string_member (result, "protocolVersion", version);
  json_object_set_object_member (result, "capabilities", capabilities);
  json_object_set_object_member (result, "serverInfo", info);
  json_object_set_string_member (result, "instructions", INSTRUCTIONS);
  return result;
}

static JsonObject *
handle_tools_list (void)
{
  g_autoptr (JsonParser) parser = json_parser_new ();
  JsonObject *result = json_object_new ();

  if (!json_parser_load_from_data (parser, TOOLS_JSON, -1, NULL))
    g_error ("Werkzeugbeschreibung ist kein gültiges JSON");
  json_object_set_member (result, "tools", json_node_copy (json_parser_get_root (parser)));
  return result;
}

static JsonObject *
handle_tools_call (JsonObject *params)
{
  const char *name = params != NULL && json_object_has_member (params, "name")
                     ? json_object_get_string_member (params, "name") : NULL;
  JsonObject *args = params != NULL ? arg_object (params, "arguments") : NULL;
  g_autoptr (JsonObject) empty = json_object_new ();
  g_autoptr (GError) error = NULL;
  GString *text = g_string_new (NULL);
  gboolean ok = FALSE, found = FALSE;
  JsonObject *result = json_object_new ();
  JsonArray *content = json_array_new ();
  JsonObject *item = json_object_new ();

  for (gsize i = 0; name != NULL && i < G_N_ELEMENTS (TOOLS); i++) {
    if (g_str_equal (TOOLS[i].name, name)) {
      found = TRUE;
      ok = TOOLS[i].func (args != NULL ? args : empty, text, &error);
    }
  }

  if (!found) {
    g_string_assign (text, "");
    g_string_append_printf (text, "Unbekanntes Werkzeug '%s'", name != NULL ? name : "");
  } else if (!ok) {
    g_string_assign (text, error != NULL ? error->message : "Unbekannter Fehler");
  }

  json_object_set_string_member (item, "type", "text");
  json_object_set_string_member (item, "text", text->str);
  json_array_add_object_element (content, item);
  json_object_set_array_member (result, "content", content);
  json_object_set_boolean_member (result, "isError", !found || !ok);
  g_string_free (text, TRUE);
  return result;
}

static void
handle_line (const char *line)
{
  g_autoptr (JsonParser) parser = json_parser_new ();
  JsonNode *root;
  JsonObject *message, *params;
  JsonNode *id;
  const char *method;

  if (!json_parser_load_from_data (parser, line, -1, NULL)) {
    send_error (NULL, -32700, "Parse error");
    return;
  }

  root = json_parser_get_root (parser);
  if (root == NULL || !JSON_NODE_HOLDS_OBJECT (root)) {
    send_error (NULL, -32600, "Invalid Request");
    return;
  }

  message = json_node_get_object (root);
  id = json_object_get_member (message, "id");
  method = json_object_has_member (message, "method") ? json_object_get_string_member (message, "method") : NULL;
  params = arg_object (message, "params");

  /* Antworten des Clients und Benachrichtigungen (ohne id) brauchen keine Antwort */
  if (method == NULL || id == NULL)
    return;

  if (g_str_equal (method, "initialize"))
    send_result (id, handle_initialize (params));
  else if (g_str_equal (method, "ping"))
    send_result (id, json_object_new ());
  else if (g_str_equal (method, "tools/list"))
    send_result (id, handle_tools_list ());
  else if (g_str_equal (method, "tools/call"))
    send_result (id, handle_tools_call (params));
  else if (g_str_equal (method, "resources/list") || g_str_equal (method, "prompts/list")) {
    JsonObject *result = json_object_new ();
    json_object_set_array_member (result, g_str_equal (method, "resources/list") ? "resources" : "prompts",
                                  json_array_new ());
    send_result (id, result);
  } else
    send_error (id, -32601, "Method not found");
}

int
main (int argc, char **argv)
{
  char *line = NULL;
  size_t capacity = 0;
  ssize_t length;

  if (argc > 1 && (g_str_equal (argv[1], "--version") || g_str_equal (argv[1], "-v"))) {
    printf ("%s %s\n", SERVER_NAME, SERVER_VERSION);
    return 0;
  }
  if (argc > 1 && (g_str_equal (argv[1], "--help") || g_str_equal (argv[1], "-h"))) {
    printf ("%s – MCP-Server für GTK-4-Oberflächen.\n"
            "Wird von einem MCP-Client gestartet und spricht JSON-RPC über stdin/stdout.\n"
            "Beispiel: claude mcp add gtkb -- %s\n", SERVER_NAME, argv[0]);
    return 0;
  }

  gtkintro_init ();

  while ((length = getline (&line, &capacity, stdin)) != -1) {
    g_strstrip (line);
    if (line[0] != '\0')
      handle_line (line);
  }

  free (line);
  return 0;
}
