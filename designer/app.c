/*
 * gtkb-designer – visueller Builder für GTK-4-Oberflächen
 *
 * Links: Palette (ziehen oder doppelklicken), Mitte: Arbeitsfläche,
 * rechts: Eigenschaften und Signale des ausgewählten Elements.
 */

#include <gtk/gtk.h>
#include "designer.h"
#include "codegen.h"

#define APP_ID "io.github.bonbon08.GtkbDesigner"

typedef void (*Continuation) (Designer *d);

static void
show_message (Designer *d, const char *message, const char *detail)
{
  GtkAlertDialog *dialog = gtk_alert_dialog_new ("%s", message);

  gtk_alert_dialog_set_detail (dialog, detail);
  gtk_alert_dialog_show (dialog, d->window);
  g_object_unref (dialog);
}

static void
show_error (Designer *d, const char *message, GError *error)
{
  show_message (d, message, error->message);
  designer_set_status (d, error->message);
}

/* ---------- Ungespeicherte Änderungen ---------- */

typedef struct {
  Designer *d;
  Continuation next;
} PendingAction;

static void
on_discard_answer (GObject *source, GAsyncResult *result, gpointer data)
{
  PendingAction *pending = data;
  int button = gtk_alert_dialog_choose_finish (GTK_ALERT_DIALOG (source), result, NULL);

  if (button == 1)
    pending->next (pending->d);
  g_free (pending);
}

/* Führt next aus – fragt vorher nach, wenn es ungespeicherte Änderungen gibt */
static void
confirm_discard (Designer *d, Continuation next)
{
  static const char *const buttons[] = { "Abbrechen", "Verwerfen", NULL };
  GtkAlertDialog *dialog;
  PendingAction *pending;

  if (!d->dirty) {
    next (d);
    return;
  }

  dialog = gtk_alert_dialog_new ("Ungespeicherte Änderungen verwerfen?");
  gtk_alert_dialog_set_detail (dialog, "Die Änderungen an der Oberfläche gehen verloren.");
  gtk_alert_dialog_set_buttons (dialog, buttons);
  gtk_alert_dialog_set_cancel_button (dialog, 0);
  gtk_alert_dialog_set_default_button (dialog, 0);

  pending = g_new0 (PendingAction, 1);
  pending->d = d;
  pending->next = next;
  gtk_alert_dialog_choose (dialog, d->window, NULL, on_discard_answer, pending);
  g_object_unref (dialog);
}

/* ---------- Dokument ---------- */

static void
replace_document (Designer *d, UiDoc *doc, char *filename)
{
  uidoc_free (d->doc);
  uidoc_assign_ids (doc);
  d->doc = doc;
  g_free (d->filename);
  d->filename = filename;
  d->selected = NULL;
  designer_structure_changed (d);
  designer_mark_dirty (d, FALSE);
}

static gboolean
load_file (Designer *d, const char *path)
{
  GError *error = NULL;
  UiDoc *doc = uidoc_parse_file (path, &error);

  if (doc == NULL) {
    show_error (d, "Datei konnte nicht geöffnet werden", error);
    g_clear_error (&error);
    return FALSE;
  }

  replace_document (d, doc, g_strdup (path));
  designer_set_status (d, "Geöffnet");
  return TRUE;
}

static gboolean
write_document (Designer *d, const char *path)
{
  GError *error = NULL;

  if (!uidoc_save (d->doc, path, &error)) {
    show_error (d, "Speichern fehlgeschlagen", error);
    g_clear_error (&error);
    return FALSE;
  }

  if (d->filename != path) {
    g_free (d->filename);
    d->filename = g_strdup (path);
  }
  designer_mark_dirty (d, FALSE);
  props_update (d); /* Handler-Prototypen nutzen den Dateinamen */

  {
    g_autofree char *text = g_strdup_printf ("Gespeichert: %s", path);
    designer_set_status (d, text);
  }
  return TRUE;
}

static GtkFileDialog *
new_ui_dialog (const char *title)
{
  GtkFileDialog *dialog = gtk_file_dialog_new ();
  GtkFileFilter *filter = gtk_file_filter_new ();
  GListStore *filters = g_list_store_new (GTK_TYPE_FILE_FILTER);

  gtk_file_dialog_set_title (dialog, title);
  gtk_file_filter_set_name (filter, "GtkBuilder-Dateien (*.ui)");
  gtk_file_filter_add_pattern (filter, "*.ui");
  g_list_store_append (filters, filter);
  gtk_file_dialog_set_filters (dialog, G_LIST_MODEL (filters));

  g_object_unref (filter);
  g_object_unref (filters);
  return dialog;
}

static void
do_new (Designer *d)
{
  replace_document (d, uidoc_new (), NULL);
  designer_set_status (d, "Neues Dokument – ziehe ein Fenster aus der Palette in die Mitte");
}

static void
on_open_done (GObject *source, GAsyncResult *result, gpointer data)
{
  Designer *d = data;
  GFile *file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, NULL);
  g_autofree char *path = NULL;

  if (file == NULL)
    return;

  path = g_file_get_path (file);
  g_object_unref (file);
  load_file (d, path);
}

static void
do_open (Designer *d)
{
  GtkFileDialog *dialog = new_ui_dialog ("UI-Datei öffnen");

  gtk_file_dialog_open (dialog, d->window, NULL, on_open_done, d);
  g_object_unref (dialog);
}

static void
on_save_as_done (GObject *source, GAsyncResult *result, gpointer data)
{
  Designer *d = data;
  GFile *file = gtk_file_dialog_save_finish (GTK_FILE_DIALOG (source), result, NULL);
  g_autofree char *path = NULL;

  if (file == NULL)
    return;

  path = g_file_get_path (file);
  g_object_unref (file);
  write_document (d, path);
}

static void
do_save_as (Designer *d)
{
  GtkFileDialog *dialog = new_ui_dialog ("UI-Datei speichern");
  g_autofree char *base = d->filename != NULL ? g_path_get_basename (d->filename) : NULL;

  gtk_file_dialog_set_initial_name (dialog, base != NULL ? base : "oberflaeche.ui");
  gtk_file_dialog_save (dialog, d->window, NULL, on_save_as_done, d);
  g_object_unref (dialog);
}

static void
do_save (Designer *d)
{
  if (d->filename == NULL)
    do_save_as (d);
  else
    write_document (d, d->filename);
}

static void
do_quit (Designer *d)
{
  d->dirty = FALSE;
  gtk_window_destroy (d->window);
}

/* ---------- Code erzeugen und Vorschau ---------- */

static void
do_export (Designer *d)
{
  g_autofree char *dir = NULL;
  g_autofree char *basename = NULL;
  g_autofree char *prefix = NULL;
  g_autofree char *type = NULL;
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  g_autoptr (GPtrArray) prototypes = NULL;
  GError *error = NULL;
  CodegenOptions options = { 0 };
  GString *detail;

  if (d->filename == NULL) {
    show_message (d, "Bitte zuerst speichern",
                  "Der Code wird neben der .ui-Datei abgelegt und nach ihr benannt.");
    return;
  }

  dir = g_path_get_dirname (d->filename);
  basename = g_path_get_basename (d->filename);
  prefix = codegen_default_prefix (basename);
  type = codegen_default_type (prefix);

  options.prefix = prefix;
  options.type_name = type;
  options.out_dir = dir;
  options.source_name = basename;

  if (!codegen_generate (d->doc, &options, &header, &source, &prototypes, &error)
      || !codegen_write (d->doc, &options, &error)) {
    show_error (d, "Code konnte nicht erzeugt werden", error);
    g_clear_error (&error);
    return;
  }

  detail = g_string_new (NULL);
  g_string_append_printf (detail, "%s.h und %s.c liegen in %s.\n\n"
                          "Im Programm: %s *ui = %s_new ();",
                          prefix, prefix, dir, type, prefix);
  if (prototypes->len > 0) {
    g_string_append (detail, "\n\nDiese Handler musst du implementieren:\n");
    for (guint i = 0; i < prototypes->len; i++)
      g_string_append_printf (detail, "\n%s", (char *) g_ptr_array_index (prototypes, i));
  }

  show_message (d, "Code erzeugt", detail->str);
  g_string_free (detail, TRUE);
  designer_set_status (d, "Code erzeugt");
}

static void
close_preview (Designer *d)
{
  GSList *objects;

  if (d->preview == NULL)
    return;

  objects = gtk_builder_get_objects (d->preview);
  for (GSList *l = objects; l != NULL; l = l->next) {
    if (GTK_IS_WINDOW (l->data))
      gtk_window_destroy (GTK_WINDOW (l->data));
  }
  g_slist_free (objects);
  g_clear_object (&d->preview);
}

static void
do_preview (Designer *d)
{
  g_autofree char *xml = uidoc_to_string (d->doc, FALSE);
  GtkBuilder *builder = gtk_builder_new ();
  GError *error = NULL;
  GSList *objects;
  gboolean shown = FALSE;

  if (!gtk_builder_add_from_string (builder, xml, -1, &error)) {
    show_error (d, "Vorschau nicht möglich", error);
    g_clear_error (&error);
    g_object_unref (builder);
    return;
  }

  close_preview (d);
  d->preview = builder;

  objects = gtk_builder_get_objects (builder);
  for (GSList *l = objects; l != NULL; l = l->next) {
    if (GTK_IS_WINDOW (l->data)) {
      gtk_window_set_transient_for (GTK_WINDOW (l->data), d->window);
      gtk_window_present (GTK_WINDOW (l->data));
      shown = TRUE;
    }
  }
  g_slist_free (objects);

  designer_set_status (d, shown ? "Vorschau geöffnet (Signale sind dort nicht verbunden)"
                                : "Keine Fenster für die Vorschau");
}

/* ---------- Aktionen ---------- */

static void
on_action (GSimpleAction *action, GVariant *parameter, gpointer data)
{
  Designer *d = data;
  const char *name = g_action_get_name (G_ACTION (action));

  if (g_str_equal (name, "new"))
    confirm_discard (d, do_new);
  else if (g_str_equal (name, "open"))
    confirm_discard (d, do_open);
  else if (g_str_equal (name, "save"))
    do_save (d);
  else if (g_str_equal (name, "save-as"))
    do_save_as (d);
  else if (g_str_equal (name, "export"))
    do_export (d);
  else if (g_str_equal (name, "preview"))
    do_preview (d);
  else if (g_str_equal (name, "delete"))
    designer_remove_selected (d);
}

static void
install_actions (Designer *d, GtkApplication *app)
{
  static const struct {
    const char *name;
    const char *accel;
  } actions[] = {
    { "new",     "<Control>n" },
    { "open",    "<Control>o" },
    { "save",    "<Control>s" },
    { "save-as", "<Control><Shift>s" },
    { "export",  "<Control>e" },
    { "preview", "<Control>p" },
    { "delete",  NULL },
  };

  for (gsize i = 0; i < G_N_ELEMENTS (actions); i++) {
    GSimpleAction *action = g_simple_action_new (actions[i].name, NULL);
    g_autofree char *detailed = g_strdup_printf ("app.%s", actions[i].name);

    g_signal_connect (action, "activate", G_CALLBACK (on_action), d);
    g_action_map_add_action (G_ACTION_MAP (app), G_ACTION (action));
    g_object_unref (action);

    if (actions[i].accel != NULL) {
      const char *accels[] = { actions[i].accel, NULL };
      gtk_application_set_accels_for_action (app, detailed, accels);
    }
  }
}

/* ---------- Palette ---------- */

static GdkContentProvider *
on_palette_prepare (GtkDragSource *source, double x, double y, gpointer data)
{
  return gdk_content_provider_new_typed (G_TYPE_STRING, (const char *) data);
}

static void
on_palette_activated (GtkListBox *box, GtkListBoxRow *row, gpointer data)
{
  Designer *d = data;
  const char *class_name = g_object_get_data (G_OBJECT (row), "class-name");

  designer_add (d, class_name, d->selected, -1);
}

static GtkWidget *
build_palette (Designer *d)
{
  GtkWidget *list = gtk_list_box_new ();

  gtk_list_box_set_selection_mode (GTK_LIST_BOX (list), GTK_SELECTION_NONE);
  gtk_list_box_set_activate_on_single_click (GTK_LIST_BOX (list), FALSE);
  g_signal_connect (list, "row-activated", G_CALLBACK (on_palette_activated), d);

  for (const ClassInfo *info = catalog_classes (); info->class_name != NULL; info++) {
    GtkWidget *row = gtk_list_box_row_new ();
    GtkWidget *label = gtk_label_new (info->label);
    GtkDragSource *drag = gtk_drag_source_new ();

    gtk_label_set_xalign (GTK_LABEL (label), 0);
    designer_set_margins (label, 6);
    gtk_widget_set_tooltip_text (row, info->class_name);
    gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), label);
    g_object_set_data (G_OBJECT (row), "class-name", (gpointer) info->class_name);

    gtk_drag_source_set_actions (drag, GDK_ACTION_COPY);
    g_signal_connect (drag, "prepare", G_CALLBACK (on_palette_prepare), (gpointer) info->class_name);
    gtk_widget_add_controller (row, GTK_EVENT_CONTROLLER (drag));

    gtk_list_box_append (GTK_LIST_BOX (list), row);
  }

  return list;
}

/* ---------- Tastatur und Schließen ---------- */

static gboolean
on_key_pressed (GtkEventControllerKey *controller, guint keyval, guint keycode,
                GdkModifierType state, gpointer data)
{
  Designer *d = data;

  /* In Textfeldern gehört Entf dem Textfeld */
  if (GTK_IS_EDITABLE (gtk_window_get_focus (d->window)))
    return FALSE;

  if (keyval == GDK_KEY_Delete || keyval == GDK_KEY_KP_Delete) {
    designer_remove_selected (d);
    return TRUE;
  }
  return FALSE;
}

static gboolean
on_close_request (GtkWindow *window, gpointer data)
{
  Designer *d = data;

  if (!d->dirty)
    return FALSE;

  confirm_discard (d, do_quit);
  return TRUE;
}

/* ---------- Aufbau ---------- */

/* Einmalig nach dem ersten Layout: rechte Seite auf ihre Breite setzen */
static gboolean
set_right_width (GtkWidget *inner, GdkFrameClock *clock, gpointer data)
{
  int width = gtk_widget_get_width (inner);

  if (width <= 0)
    return G_SOURCE_CONTINUE;

  gtk_paned_set_position (GTK_PANED (inner), width - 340);
  return G_SOURCE_REMOVE;
}

static void
load_css (void)
{
  GtkCssProvider *css = gtk_css_provider_new ();

  gtk_css_provider_load_from_string (css,
    /* Leere Container sichtbar machen, damit man darauf ablegen kann */
    ".design-empty { min-width: 140px; min-height: 60px;"
    "  border: 1px dashed alpha(currentColor, 0.5); border-radius: 6px; }"
    /* Die Arbeitsfläche sieht aus wie ein Fenster */
    ".design-window { background-color: @theme_bg_color;"
    "  border: 1px solid alpha(black, 0.25); border-radius: 8px;"
    "  box-shadow: 0 2px 10px alpha(black, 0.25); }");
  gtk_style_context_add_provider_for_display (gdk_display_get_default (),
                                              GTK_STYLE_PROVIDER (css),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref (css);
}

static GtkWidget *
header_button (const char *label, const char *action, const char *tooltip)
{
  GtkWidget *button = gtk_button_new_with_label (label);

  gtk_actionable_set_action_name (GTK_ACTIONABLE (button), action);
  gtk_widget_set_tooltip_text (button, tooltip);
  return button;
}

void
build_ui (Designer *d, GtkApplication *app)
{
  GtkWidget *header = gtk_header_bar_new ();
  GtkWidget *left = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  GtkWidget *right = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  GtkWidget *palette_hint = gtk_label_new ("Ziehen oder doppelklicken");
  GtkWidget *palette_scroll = gtk_scrolled_window_new ();
  GtkWidget *canvas_scroll = gtk_scrolled_window_new ();
  GtkWidget *right_scroll = gtk_scrolled_window_new ();
  GtkWidget *inner = gtk_paned_new (GTK_ORIENTATION_HORIZONTAL);
  GtkWidget *outer = gtk_paned_new (GTK_ORIENTATION_HORIZONTAL);
  GtkWidget *content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  GtkWidget *canvas;
  GtkEventController *keys;

  d->app = app;
  load_css ();
  install_actions (d, app);

  d->window = GTK_WINDOW (gtk_application_window_new (app));
  gtk_window_set_default_size (d->window, 1280, 800);
  gtk_window_set_titlebar (d->window, header);
  g_signal_connect (d->window, "close-request", G_CALLBACK (on_close_request), d);

  keys = gtk_event_controller_key_new ();
  g_signal_connect (keys, "key-pressed", G_CALLBACK (on_key_pressed), d);
  gtk_widget_add_controller (GTK_WIDGET (d->window), keys);

  gtk_header_bar_pack_start (GTK_HEADER_BAR (header), header_button ("Neu", "app.new", "Strg+N"));
  gtk_header_bar_pack_start (GTK_HEADER_BAR (header), header_button ("Öffnen", "app.open", "Strg+O"));
  gtk_header_bar_pack_start (GTK_HEADER_BAR (header), header_button ("Speichern", "app.save", "Strg+S"));
  gtk_header_bar_pack_start (GTK_HEADER_BAR (header),
                             header_button ("Speichern unter", "app.save-as", "Strg+Umschalt+S"));
  gtk_header_bar_pack_end (GTK_HEADER_BAR (header), header_button ("Vorschau", "app.preview", "Strg+P"));
  gtk_header_bar_pack_end (GTK_HEADER_BAR (header),
                           header_button ("Code erzeugen", "app.export", "Strg+E"));

  /* Links: Palette */
  designer_set_margins (left, 8);
  gtk_widget_set_size_request (left, 190, -1);
  gtk_box_append (GTK_BOX (left), designer_heading ("Elemente"));
  gtk_widget_add_css_class (palette_hint, "dim-label");
  gtk_label_set_xalign (GTK_LABEL (palette_hint), 0);
  gtk_box_append (GTK_BOX (left), palette_hint);
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (palette_scroll), build_palette (d));
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (palette_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_widget_set_vexpand (palette_scroll, TRUE);
  gtk_box_append (GTK_BOX (left), palette_scroll);

  /* Mitte: Arbeitsfläche */
  canvas = canvas_new (d);
  designer_set_margins (canvas, 24);
  gtk_widget_set_halign (canvas, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (canvas, GTK_ALIGN_CENTER);
  gtk_widget_add_css_class (canvas, "design-window");
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (canvas_scroll), canvas);

  /* Rechts: Eigenschaften */
  designer_set_margins (right, 8);
  d->props_box = GTK_BOX (gtk_box_new (GTK_ORIENTATION_VERTICAL, 8));
  gtk_box_append (GTK_BOX (right), GTK_WIDGET (d->props_box));
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (right_scroll), right);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (right_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_width (GTK_SCROLLED_WINDOW (right_scroll), FALSE);
  gtk_widget_set_size_request (right_scroll, 340, -1);

  /* Links fest, rechts fest, die Arbeitsfläche füllt den Rest */
  gtk_paned_set_start_child (GTK_PANED (inner), canvas_scroll);
  gtk_paned_set_end_child (GTK_PANED (inner), right_scroll);
  gtk_paned_set_resize_end_child (GTK_PANED (inner), FALSE);
  gtk_paned_set_shrink_start_child (GTK_PANED (inner), FALSE);
  gtk_paned_set_start_child (GTK_PANED (outer), left);
  gtk_paned_set_end_child (GTK_PANED (outer), inner);
  gtk_paned_set_resize_start_child (GTK_PANED (outer), FALSE);
  gtk_paned_set_shrink_start_child (GTK_PANED (outer), FALSE);
  gtk_paned_set_position (GTK_PANED (outer), 210);
  gtk_widget_add_tick_callback (inner, set_right_width, NULL, NULL);
  gtk_widget_set_vexpand (outer, TRUE);

  d->status = GTK_LABEL (gtk_label_new ("Ziehe ein Fenster aus der Palette in die Mitte"));
  gtk_label_set_xalign (d->status, 0);
  gtk_label_set_ellipsize (d->status, PANGO_ELLIPSIZE_END);
  designer_set_margins (GTK_WIDGET (d->status), 6);

  gtk_box_append (GTK_BOX (content), outer);
  gtk_box_append (GTK_BOX (content), GTK_WIDGET (d->status));
  gtk_window_set_child (d->window, content);
}

/* ---------- Anwendung ---------- */

static void
ensure_window (Designer *d, GtkApplication *app)
{
  if (d->window != NULL)
    return;

  build_ui (d, app);
  designer_structure_changed (d);
  designer_mark_dirty (d, FALSE);
}

static void
on_activate (GtkApplication *app, gpointer data)
{
  Designer *d = data;

  ensure_window (d, app);
  gtk_window_present (d->window);
}

static void
on_open (GApplication *app, GFile **files, int n_files, const char *hint, gpointer data)
{
  Designer *d = data;
  g_autofree char *path = n_files > 0 ? g_file_get_path (files[0]) : NULL;

  ensure_window (d, GTK_APPLICATION (app));
  if (path != NULL)
    load_file (d, path);
  gtk_window_present (d->window);
}

static void
on_shutdown (GApplication *app, gpointer data)
{
  Designer *d = data;

  close_preview (d);
  canvas_clear (d);
  uidoc_free (d->doc);
  g_free (d->filename);
  g_free (d);
}

int
designer_run (int argc, char **argv)
{
  GtkApplication *app = gtk_application_new (APP_ID, G_APPLICATION_HANDLES_OPEN | G_APPLICATION_NON_UNIQUE);
  Designer *d = g_new0 (Designer, 1);
  int status;

  d->doc = uidoc_new ();

  g_signal_connect (app, "activate", G_CALLBACK (on_activate), d);
  g_signal_connect (app, "open", G_CALLBACK (on_open), d);
  g_signal_connect (app, "shutdown", G_CALLBACK (on_shutdown), d);

  status = g_application_run (G_APPLICATION (app), argc, argv);
  g_object_unref (app);
  return status;
}
