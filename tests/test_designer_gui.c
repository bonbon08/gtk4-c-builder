/*
 * GUI-Test des Designers: baut das echte Fenster auf und bedient Palette,
 * Arbeitsfläche (inklusive Drag & Drop über den Drop-Target) und Panel.
 * Braucht ein Display; run-gui.sh stellt ein Broadway-Display bereit.
 */

#include <string.h>
#include <glib/gstdio.h>
#include "designer.h"
#include "codegen.h"

static void
pump (void)
{
  for (int i = 0; i < 30; i++) {
    while (g_main_context_iteration (NULL, FALSE))
      ;
    g_usleep (10000);
  }
}

static UiNode *
child_node (UiNode *node, guint index)
{
  return ((UiChild *) g_ptr_array_index (node->children, index))->node;
}

static GtkDropTarget *
canvas_drop_target_controller (Designer *d)
{
  GListModel *controllers = gtk_widget_observe_controllers (GTK_WIDGET (d->canvas));
  GtkDropTarget *found = NULL;

  for (guint i = 0; i < g_list_model_get_n_items (controllers) && found == NULL; i++) {
    GObject *controller = g_list_model_get_item (controllers, i);

    if (GTK_IS_DROP_TARGET (controller))
      found = GTK_DROP_TARGET (controller);
    g_object_unref (controller);
  }
  g_object_unref (controllers);
  return found;
}

/* Simuliert das Ablegen eines Textes (Klassenname oder "move:…") an (x, y) */
static gboolean
drop (Designer *d, const char *text, double x, double y)
{
  GtkDropTarget *target = canvas_drop_target_controller (d);
  GValue value = G_VALUE_INIT;
  gboolean handled = FALSE;

  g_assert_nonnull (target);
  g_value_init (&value, G_TYPE_STRING);
  g_value_set_string (&value, text);
  g_signal_emit_by_name (target, "drop", &value, x, y, &handled);
  g_value_unset (&value);
  pump ();
  return handled;
}

static void
center_of (Designer *d, UiNode *node, double *x, double *y)
{
  GtkWidget *widget = g_hash_table_lookup (d->node_widgets, node);
  graphene_rect_t bounds;

  g_assert_nonnull (widget);
  g_assert_true (gtk_widget_compute_bounds (widget, GTK_WIDGET (d->canvas), &bounds));
  *x = bounds.origin.x + bounds.size.width / 2;
  *y = bounds.origin.y + bounds.size.height / 2;
}

static GtkWidget *
find_button (GtkWidget *root, const char *label)
{
  for (GtkWidget *child = gtk_widget_get_first_child (root); child != NULL;
       child = gtk_widget_get_next_sibling (child)) {
    GtkWidget *found;

    if (GTK_IS_BUTTON (child) && g_strcmp0 (gtk_button_get_label (GTK_BUTTON (child)), label) == 0)
      return child;
    if ((found = find_button (child, label)) != NULL)
      return found;
  }
  return NULL;
}

static void
test_designer (void)
{
  g_autoptr (GtkApplication) app = gtk_application_new ("io.github.bonbon08.GtkbDesignerTest",
                                                        G_APPLICATION_NON_UNIQUE);
  Designer *d = g_new0 (Designer, 1);
  UiNode *root, *box, *button, *label, *entry;
  GtkWidget *add_signal;
  double x, y, height;
  g_autofree char *dir = g_dir_make_tmp ("gtkb-designer-XXXXXX", NULL);
  g_autofree char *path = g_build_filename (dir, "test_window.ui", NULL);
  g_autoptr (GError) error = NULL;
  CodegenOptions options = { "test_window", "TestWindow", NULL, "test_window.ui" };
  UiDoc *loaded;

  g_application_register (G_APPLICATION (app), NULL, NULL);
  d->doc = uidoc_new ();
  build_ui (d, app);
  designer_structure_changed (d);
  gtk_window_present (d->window);
  pump ();

  /* Fenster und Knopf über die Palette (wie ein Doppelklick) */
  designer_add (d, "GtkWindow", NULL, -1);
  designer_add (d, "GtkButton", d->selected, -1);
  pump ();
  root = uiedit_root (d->doc);
  box = child_node (root, 0);
  button = child_node (box, 0);
  g_assert_cmpstr (box->class_name, ==, "GtkBox");
  g_assert_true (d->selected == button);

  /* Arbeitsfläche hat die Fenstergröße und trifft den Knopf */
  g_assert_cmpint (gtk_widget_get_width (GTK_WIDGET (d->canvas)), >=, 380);
  center_of (d, button, &x, &y);
  g_assert_true (canvas_node_at (d, x, y) == button);

  /* Drop aus der Palette: über dem Knopf landet die Beschriftung davor */
  g_assert_true (drop (d, "GtkLabel", x, y - 8));
  label = child_node (box, 0);
  g_assert_cmpstr (label->class_name, ==, "GtkLabel");
  g_assert_true (child_node (box, 1) == button);

  /* Drop in den freien Bereich unten: landet am Ende */
  height = gtk_widget_get_height (GTK_WIDGET (d->canvas));
  g_assert_true (drop (d, "GtkEntry", x, height - 10));
  entry = child_node (box, 2);
  g_assert_cmpstr (entry->class_name, ==, "GtkEntry");

  /* Verschieben per Drop: die Beschriftung ans Ende */
  {
    g_autofree char *move = g_strdup_printf ("move:%p", (void *) label);
    g_assert_true (drop (d, move, x, height - 10));
  }
  g_assert_true (child_node (box, 2) == label);
  g_assert_false (drop (d, "KeineKlasse", x, y));

  /* Signal über das Panel hinzufügen */
  designer_select (d, button);
  pump ();
  add_signal = find_button (GTK_WIDGET (d->props_box), "Signal hinzufügen");
  g_assert_nonnull (add_signal);
  g_signal_emit_by_name (add_signal, "clicked");
  pump ();
  g_assert_cmpuint (button->signals->len, ==, 1);
  g_assert_cmpstr (((UiSignal *) g_ptr_array_index (button->signals, 0))->name, ==, "clicked");

  /* Die Arbeitsfläche lädt trotz Signal (Signale werden dort weggelassen) */
  g_assert_nonnull (g_hash_table_lookup (d->node_widgets, button));

  /* Speichern, Laden und Code erzeugen */
  g_assert_true (uidoc_save (d->doc, path, &error));
  loaded = uidoc_parse_file (path, &error);
  g_assert_no_error (error);
  g_assert_nonnull (uidoc_find_id (loaded, button->id));
  options.out_dir = dir;
  g_assert_true (codegen_write (loaded, &options, &error));
  g_assert_no_error (error);
  uidoc_free (loaded);

  /* Entfernen */
  designer_select (d, entry);
  designer_remove_selected (d);
  pump ();
  g_assert_cmpuint (box->children->len, ==, 2);
  g_assert_null (d->selected);

  canvas_clear (d);
  gtk_window_destroy (d->window);
  uidoc_free (d->doc);
  g_free (d);
}

int
main (int argc, char **argv)
{
  if (!gtk_init_check ()) {
    g_printerr ("Kein Display – Test übersprungen\n");
    return 77;
  }

  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/designer/gui", test_designer);
  return g_test_run ();
}
