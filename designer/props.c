/*
 * Rechte Seite: Eigenschaften und Signale des ausgewählten Elements
 *
 * Jede Standard-Eigenschaft hat eine Checkbox. Ist sie aus, steht die
 * Eigenschaft nicht in der .ui-Datei und GTK nimmt den Standardwert.
 */

#include "designer.h"
#include "codegen.h"
#include "gtkintro.h"

typedef struct {
  Designer *d;
  GPtrArray *list;            /* UiProp* – Eigenschaften des Elements oder Layout-Eigenschaften */
  const PropSpec *spec;
  GtkWidget *check;
  GtkWidget *editor;
} PropRow;

typedef struct {
  Designer *d;
  UiNode *node;
  UiSignal *signal;
  GtkWidget *signature;       /* Label mit dem Handler-Prototyp */
} SignalRow;

static void
clear_box (GtkBox *box)
{
  GtkWidget *child;

  while ((child = gtk_widget_get_first_child (GTK_WIDGET (box))) != NULL)
    gtk_box_remove (box, child);
}

static GtkWidget *
hint_label (const char *text)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_xalign (GTK_LABEL (label), 0);
  gtk_widget_add_css_class (label, "dim-label");
  gtk_widget_add_css_class (label, "caption");
  return label;
}

/* ---------- Standard-Eigenschaften ---------- */

static char *
read_editor (PropRow *pr)
{
  switch (pr->spec->type) {
    case PROP_STRING:
      return g_strdup (gtk_editable_get_text (GTK_EDITABLE (pr->editor)));
    case PROP_BOOL:
      return g_strdup (gtk_switch_get_active (GTK_SWITCH (pr->editor)) ? "true" : "false");
    case PROP_INT:
      return g_strdup_printf ("%d", (int) gtk_spin_button_get_value (GTK_SPIN_BUTTON (pr->editor)));
    case PROP_DOUBLE: {
      char buffer[G_ASCII_DTOSTR_BUF_SIZE];
      return g_strdup (g_ascii_formatd (buffer, sizeof buffer, "%g",
                                        gtk_spin_button_get_value (GTK_SPIN_BUTTON (pr->editor))));
    }
    case PROP_ENUM:
      return g_strdup (pr->spec->choices[gtk_drop_down_get_selected (GTK_DROP_DOWN (pr->editor))]);
  }
  return g_strdup (pr->spec->def);
}

static void
prop_row_changed (PropRow *pr)
{
  g_autofree char *value = read_editor (pr);

  uiprop_set (pr->list, pr->spec->name, value);
  designer_property_changed (pr->d);
}

static void
on_entry_changed (GtkEditable *editable, gpointer data)
{
  prop_row_changed (data);
}

static void
on_notify_changed (GObject *object, GParamSpec *pspec, gpointer data)
{
  prop_row_changed (data);
}

static void
on_spin_changed (GtkSpinButton *spin, gpointer data)
{
  prop_row_changed (data);
}

static void
on_check_toggled (GtkCheckButton *check, gpointer data)
{
  PropRow *pr = data;
  gboolean active = gtk_check_button_get_active (check);

  gtk_widget_set_sensitive (pr->editor, active);
  if (active) {
    prop_row_changed (pr);
  } else {
    uiprop_remove (pr->list, pr->spec->name);
    designer_property_changed (pr->d);
  }
}

static GtkWidget *
make_editor (PropRow *pr, const char *value)
{
  const PropSpec *spec = pr->spec;

  switch (spec->type) {
    case PROP_STRING: {
      GtkWidget *entry = gtk_entry_new ();

      gtk_editable_set_text (GTK_EDITABLE (entry), value);
      g_signal_connect (entry, "changed", G_CALLBACK (on_entry_changed), pr);
      return entry;
    }
    case PROP_BOOL: {
      GtkWidget *sw = gtk_switch_new ();

      gtk_switch_set_active (GTK_SWITCH (sw), g_str_equal (value, "true") || g_str_equal (value, "1")
                                                || g_str_equal (value, "yes"));
      gtk_widget_set_halign (sw, GTK_ALIGN_START);
      g_signal_connect (sw, "notify::active", G_CALLBACK (on_notify_changed), pr);
      return sw;
    }
    case PROP_INT:
    case PROP_DOUBLE: {
      gboolean is_int = spec->type == PROP_INT;
      GtkWidget *spin = gtk_spin_button_new_with_range (spec->min, spec->max, is_int ? 1 : 0.05);

      gtk_spin_button_set_digits (GTK_SPIN_BUTTON (spin), is_int ? 0 : 2);
      gtk_spin_button_set_value (GTK_SPIN_BUTTON (spin), g_ascii_strtod (value, NULL));
      g_signal_connect (spin, "value-changed", G_CALLBACK (on_spin_changed), pr);
      return spin;
    }
    case PROP_ENUM: {
      GtkWidget *dropdown = gtk_drop_down_new_from_strings (spec->choices);
      guint index = 0;

      for (guint i = 0; spec->choices[i] != NULL; i++) {
        if (g_str_equal (spec->choices[i], value))
          index = i;
      }
      gtk_drop_down_set_selected (GTK_DROP_DOWN (dropdown), index);
      g_signal_connect (dropdown, "notify::selected", G_CALLBACK (on_notify_changed), pr);
      return dropdown;
    }
  }
  return gtk_label_new (value);
}

static void
add_prop_row (Designer *d, GPtrArray *list, const PropSpec *spec)
{
  PropRow *pr = g_new0 (PropRow, 1);
  GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *label = gtk_label_new (spec->label);
  UiProp *prop = uiprop_find (list, spec->name);
  g_autofree char *tooltip = g_strdup_printf ("GTK-Eigenschaft „%s“", spec->name);

  pr->d = d;
  pr->list = list;
  pr->spec = spec;
  pr->check = gtk_check_button_new ();
  gtk_check_button_set_active (GTK_CHECK_BUTTON (pr->check), prop != NULL);
  gtk_widget_set_tooltip_text (pr->check, "Eigenschaft in die .ui-Datei schreiben");
  pr->editor = make_editor (pr, prop != NULL ? prop->value : spec->def);
  gtk_widget_set_sensitive (pr->editor, prop != NULL);
  gtk_widget_set_hexpand (pr->editor, TRUE);

  gtk_label_set_xalign (GTK_LABEL (label), 0);
  gtk_label_set_wrap (GTK_LABEL (label), TRUE);
  gtk_widget_set_size_request (label, 110, -1);
  gtk_widget_set_tooltip_text (label, tooltip);

  g_signal_connect (pr->check, "toggled", G_CALLBACK (on_check_toggled), pr);
  g_object_set_data_full (G_OBJECT (row), "prop-row", pr, g_free);

  gtk_box_append (GTK_BOX (row), pr->check);
  gtk_box_append (GTK_BOX (row), label);
  gtk_box_append (GTK_BOX (row), pr->editor);
  gtk_box_append (d->props_box, row);
}

/* ---------- Weitere Eigenschaften (nicht in der Standardliste) ---------- */

static void
on_free_value_changed (GtkEditable *editable, gpointer data)
{
  UiProp *prop = data;
  Designer *d = g_object_get_data (G_OBJECT (editable), "designer");

  g_free (prop->value);
  prop->value = g_strdup (gtk_editable_get_text (editable));
  designer_property_changed (d);
}

static void
on_free_remove (GtkButton *button, gpointer data)
{
  Designer *d = data;
  UiProp *prop = g_object_get_data (G_OBJECT (button), "prop");

  if (d->selected != NULL)
    g_ptr_array_remove (d->selected->props, prop);
  designer_property_changed (d);
  props_update (d);
}

static void
on_free_add (GtkButton *button, gpointer data)
{
  Designer *d = data;
  GtkEditable *name_entry = g_object_get_data (G_OBJECT (button), "name-entry");
  const char *name = gtk_editable_get_text (name_entry);

  if (d->selected == NULL || name[0] == '\0')
    return;
  if (uiprop_find (d->selected->props, name) == NULL)
    uiprop_set (d->selected->props, name, "");
  designer_property_changed (d);
  props_update (d);
}

static gboolean
is_standard_prop (GPtrArray *specs, const char *name)
{
  for (guint i = 0; i < specs->len; i++) {
    const PropSpec *spec = g_ptr_array_index (specs, i);

    if (g_str_equal (spec->name, name))
      return TRUE;
  }
  return FALSE;
}

static void
add_free_props (Designer *d, UiNode *node, GPtrArray *specs)
{
  GtkWidget *add_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *name_entry = gtk_entry_new ();
  GtkWidget *add_button = gtk_button_new_from_icon_name ("list-add-symbolic");

  gtk_box_append (d->props_box, designer_heading ("Weitere Eigenschaften"));

  for (guint i = 0; i < node->props->len; i++) {
    UiProp *prop = g_ptr_array_index (node->props, i);
    GtkWidget *row, *label, *value, *remove;

    if (is_standard_prop (specs, prop->name))
      continue;

    row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    label = gtk_label_new (prop->name);
    value = gtk_entry_new ();
    remove = gtk_button_new_from_icon_name ("user-trash-symbolic");

    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_widget_set_size_request (label, 134, -1);
    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_editable_set_text (GTK_EDITABLE (value), prop->value);
    gtk_widget_set_hexpand (value, TRUE);
    g_object_set_data (G_OBJECT (value), "designer", d);
    g_signal_connect (value, "changed", G_CALLBACK (on_free_value_changed), prop);
    g_object_set_data (G_OBJECT (remove), "prop", prop);
    g_signal_connect (remove, "clicked", G_CALLBACK (on_free_remove), d);

    gtk_box_append (GTK_BOX (row), label);
    gtk_box_append (GTK_BOX (row), value);
    gtk_box_append (GTK_BOX (row), remove);
    gtk_box_append (d->props_box, row);
  }

  gtk_entry_set_placeholder_text (GTK_ENTRY (name_entry), "GTK-Eigenschaft, z. B. css-classes");
  gtk_widget_set_hexpand (name_entry, TRUE);
  g_object_set_data (G_OBJECT (add_button), "name-entry", name_entry);
  g_signal_connect (add_button, "clicked", G_CALLBACK (on_free_add), d);
  gtk_box_append (GTK_BOX (add_row), name_entry);
  gtk_box_append (GTK_BOX (add_row), add_button);
  gtk_box_append (d->props_box, add_row);
}

/* ---------- Signale ---------- */

static char *
user_type_name (Designer *d)
{
  g_autofree char *base = NULL;
  g_autofree char *prefix = NULL;

  if (d->filename == NULL)
    return g_strdup ("Ui");
  base = g_path_get_basename (d->filename);
  prefix = codegen_default_prefix (base);
  return codegen_default_type (prefix);
}

static void
update_signature (SignalRow *sr)
{
  g_autofree char *type = user_type_name (sr->d);
  g_autofree char *prototype = NULL;
  g_autoptr (GError) error = NULL;

  if (sr->signal->handler[0] == '\0') {
    gtk_label_set_text (GTK_LABEL (sr->signature), "Handler-Namen eingeben");
    return;
  }

  prototype = gtkintro_handler_prototype (sr->node->class_name, sr->signal->name, sr->signal->swapped,
                                          type, sr->signal->handler, &error);
  gtk_label_set_text (GTK_LABEL (sr->signature), prototype != NULL ? prototype : error->message);
}

static void
on_signal_selected (GObject *object, GParamSpec *pspec, gpointer data)
{
  SignalRow *sr = data;
  GtkStringObject *item = gtk_drop_down_get_selected_item (GTK_DROP_DOWN (object));

  if (item == NULL)
    return;
  g_free (sr->signal->name);
  sr->signal->name = g_strdup (gtk_string_object_get_string (item));
  update_signature (sr);
  designer_mark_dirty (sr->d, TRUE);
}

static void
on_handler_changed (GtkEditable *editable, gpointer data)
{
  SignalRow *sr = data;
  const char *text = gtk_editable_get_text (editable);

  g_free (sr->signal->handler);
  sr->signal->handler = g_strdup (text);
  if (text[0] != '\0' && !ui_is_c_identifier (text))
    gtk_widget_add_css_class (GTK_WIDGET (editable), "error");
  else
    gtk_widget_remove_css_class (GTK_WIDGET (editable), "error");
  update_signature (sr);
  designer_mark_dirty (sr->d, TRUE);
}

static void
on_signal_remove (GtkButton *button, gpointer data)
{
  SignalRow *sr = data;
  Designer *d = sr->d;

  g_ptr_array_remove (sr->node->signals, sr->signal);
  designer_mark_dirty (d, TRUE);
  props_update (d);
}

static void
add_signal_row (Designer *d, UiNode *node, UiSignal *signal, GPtrArray *names)
{
  SignalRow *sr = g_new0 (SignalRow, 1);
  GtkWidget *outer = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
  GtkWidget *row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *handler = gtk_entry_new ();
  GtkWidget *remove = gtk_button_new_from_icon_name ("user-trash-symbolic");
  GtkStringList *list = gtk_string_list_new (NULL);
  GtkWidget *dropdown;
  guint selected = GTK_INVALID_LIST_POSITION;

  sr->d = d;
  sr->node = node;
  sr->signal = signal;

  for (guint i = 0; i < names->len; i++) {
    const char *name = g_ptr_array_index (names, i);

    gtk_string_list_append (list, name);
    if (g_str_equal (name, signal->name))
      selected = i;
  }
  /* Signale mit Detail (z. B. notify::active) stehen nicht in der Liste */
  if (selected == GTK_INVALID_LIST_POSITION) {
    gtk_string_list_append (list, signal->name);
    selected = names->len;
  }

  dropdown = gtk_drop_down_new (G_LIST_MODEL (list),
                                gtk_property_expression_new (GTK_TYPE_STRING_OBJECT, NULL, "string"));
  gtk_drop_down_set_enable_search (GTK_DROP_DOWN (dropdown), TRUE);
  gtk_drop_down_set_selected (GTK_DROP_DOWN (dropdown), selected);
  gtk_widget_set_size_request (dropdown, 130, -1);

  gtk_editable_set_text (GTK_EDITABLE (handler), signal->handler);
  gtk_entry_set_placeholder_text (GTK_ENTRY (handler), "Handler-Funktion");
  gtk_widget_set_hexpand (handler, TRUE);

  sr->signature = hint_label ("");
  gtk_label_set_selectable (GTK_LABEL (sr->signature), TRUE);
  update_signature (sr);

  g_signal_connect (dropdown, "notify::selected", G_CALLBACK (on_signal_selected), sr);
  g_signal_connect (handler, "changed", G_CALLBACK (on_handler_changed), sr);
  g_signal_connect (remove, "clicked", G_CALLBACK (on_signal_remove), sr);
  g_object_set_data_full (G_OBJECT (outer), "signal-row", sr, g_free);

  gtk_box_append (GTK_BOX (row), dropdown);
  gtk_box_append (GTK_BOX (row), handler);
  gtk_box_append (GTK_BOX (row), remove);
  gtk_box_append (GTK_BOX (outer), row);
  gtk_box_append (GTK_BOX (outer), sr->signature);
  gtk_box_append (d->props_box, outer);
}

static void
on_signal_add (GtkButton *button, gpointer data)
{
  Designer *d = data;
  UiNode *node = d->selected;
  g_autoptr (GPtrArray) names = NULL;
  const char *signal = "clicked";
  g_autofree char *handler = NULL;
  g_autofree char *signal_part = NULL;

  if (node == NULL)
    return;

  /* Ein sinnvolles Standardsignal je nach Element */
  names = gtkintro_list_signals (node->class_name);
  if (!g_ptr_array_find_with_equal_func (names, "clicked", g_str_equal, NULL)) {
    static const char *const preferred[] = { "toggled", "changed", "activate", "state-set",
                                             "close-request", "destroy", NULL };
    signal = NULL;
    for (const char *const *p = preferred; *p != NULL && signal == NULL; p++) {
      if (g_ptr_array_find_with_equal_func (names, *p, g_str_equal, NULL))
        signal = *p;
    }
    if (signal == NULL)
      signal = names->len > 0 ? g_ptr_array_index (names, 0) : "destroy";
  }

  signal_part = g_strdelimit (g_strdup (signal), "-:", '_');
  handler = g_strdup_printf ("on_%s_%s", node->id != NULL ? node->id : "widget", signal_part);
  g_ptr_array_add (node->signals, uisignal_new (signal, handler));
  designer_mark_dirty (d, TRUE);
  props_update (d);
}

static void
add_signals (Designer *d, UiNode *node)
{
  g_autoptr (GPtrArray) names = gtkintro_list_signals (node->class_name);
  GtkWidget *add_button = gtk_button_new_with_label ("Signal hinzufügen");

  gtk_box_append (d->props_box, designer_heading ("Signale"));
  if (node->signals->len == 0)
    gtk_box_append (d->props_box,
                    hint_label ("Signale verbinden Ereignisse wie Klicks mit Funktionen in deinem Code."));

  for (guint i = 0; i < node->signals->len; i++)
    add_signal_row (d, node, g_ptr_array_index (node->signals, i), names);

  g_signal_connect (add_button, "clicked", G_CALLBACK (on_signal_add), d);
  gtk_box_append (d->props_box, add_button);
}

/* ---------- ID und Aufbau ---------- */

static void
check_id (Designer *d, GtkWidget *entry, const char *text)
{
  UiNode *other = text[0] != '\0' ? uidoc_find_id (d->doc, text) : NULL;

  if (text[0] == '\0') {
    gtk_widget_add_css_class (entry, "error");
    designer_set_status (d, "Ohne ID kann das Element nicht im Code angesprochen werden");
  } else if (!ui_is_c_identifier (text)) {
    gtk_widget_add_css_class (entry, "error");
    designer_set_status (d, "Die ID muss ein gültiger C-Bezeichner sein (Buchstaben, Ziffern, _)");
  } else if (other != NULL && other != d->selected) {
    gtk_widget_add_css_class (entry, "error");
    designer_set_status (d, "Diese ID gibt es schon");
  } else {
    gtk_widget_remove_css_class (entry, "error");
  }
}

static void
on_id_changed (GtkEditable *editable, gpointer data)
{
  Designer *d = data;
  const char *text = gtk_editable_get_text (editable);

  if (d->selected == NULL)
    return;

  check_id (d, GTK_WIDGET (editable), text);
  g_free (d->selected->id);
  d->selected->id = text[0] != '\0' ? g_strdup (text) : NULL;
  designer_property_changed (d);
}

static void
on_delete_clicked (GtkButton *button, gpointer data)
{
  designer_remove_selected (data);
}

void
props_update (Designer *d)
{
  UiNode *node = d->selected;
  UiNode *parent = NULL;
  UiChild *link;
  const ClassInfo *info;
  GtkWidget *id_row, *id_entry, *delete_button;
  g_autoptr (GPtrArray) specs = NULL;

  clear_box (d->props_box);

  if (node == NULL) {
    gtk_box_append (d->props_box,
                    hint_label ("Klicke ein Element im Fenster an, um seine Eigenschaften zu sehen."));
    return;
  }

  info = catalog_class (node->class_name);
  gtk_box_append (d->props_box, designer_heading (info != NULL ? info->label : node->class_name));
  gtk_box_append (d->props_box, hint_label (node->class_name));

  id_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  id_entry = gtk_entry_new ();
  gtk_editable_set_text (GTK_EDITABLE (id_entry), node->id != NULL ? node->id : "");
  gtk_widget_set_hexpand (id_entry, TRUE);
  gtk_widget_set_tooltip_text (id_entry, "Name des Feldes in der erzeugten Struktur");
  g_signal_connect (id_entry, "changed", G_CALLBACK (on_id_changed), d);
  gtk_box_append (GTK_BOX (id_row), gtk_label_new ("ID"));
  gtk_box_append (GTK_BOX (id_row), id_entry);
  gtk_box_append (d->props_box, id_row);

  delete_button = gtk_button_new_with_label ("Element entfernen");
  gtk_widget_add_css_class (delete_button, "destructive-action");
  g_signal_connect (delete_button, "clicked", G_CALLBACK (on_delete_clicked), d);
  gtk_box_append (d->props_box, delete_button);

  /* Position im Gitter gehört zur Verbindung, nicht zum Element */
  link = uidoc_find_link (d->doc, node, &parent);
  if (link != NULL && parent != NULL) {
    g_autoptr (GPtrArray) child_specs = catalog_child_specs (parent->class_name);

    if (child_specs->len > 0) {
      gtk_box_append (d->props_box, designer_heading ("Position im Gitter"));
      for (guint i = 0; i < child_specs->len; i++)
        add_prop_row (d, link->props, g_ptr_array_index (child_specs, i));
    }
  }

  add_signals (d, node);

  gtk_box_append (d->props_box, designer_heading ("Eigenschaften"));
  specs = catalog_prop_specs (node->class_name);
  for (guint i = 0; i < specs->len; i++)
    add_prop_row (d, node->props, g_ptr_array_index (specs, i));

  add_free_props (d, node, specs);

  if (node->extras->len > 0) {
    g_autofree char *text = g_strdup_printf ("%u weitere XML-Elemente (z. B. <style>) werden "
                                             "unverändert gespeichert.", node->extras->len);
    gtk_box_append (d->props_box, hint_label (text));
  }
}
