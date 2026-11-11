/*
 * Tests für Datenmodell (uitree), Katalog und Bearbeitungsregeln (edit)
 */

#include <string.h>
#include <glib.h>
#include "uitree.h"
#include "catalog.h"
#include "edit.h"

static const char *SAMPLE =
  "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
  "<interface>\n"
  "  <requires lib=\"gtk\" version=\"4.0\"/>\n"
  "  <object class=\"GtkWindow\" id=\"win\">\n"
  "    <property name=\"title\" translatable=\"yes\">Titel &amp; mehr</property>\n"
  "    <child>\n"
  "      <object class=\"GtkGrid\" id=\"grid\">\n"
  "        <child>\n"
  "          <object class=\"GtkButton\" id=\"ok\">\n"
  "            <property name=\"label\">OK</property>\n"
  "            <signal name=\"clicked\" handler=\"on_ok\" swapped=\"yes\" after=\"yes\"/>\n"
  "            <style><class name=\"suggested-action\"/></style>\n"
  "            <layout><property name=\"row\">1</property><property name=\"column\">2</property></layout>\n"
  "          </object>\n"
  "        </child>\n"
  "        <child>\n"
  "          <object class=\"GtkSpinButton\" id=\"spin\">\n"
  "            <property name=\"adjustment\"><object class=\"GtkAdjustment\"><property name=\"upper\">10</property></object></property>\n"
  "          </object>\n"
  "        </child>\n"
  "      </object>\n"
  "    </child>\n"
  "  </object>\n"
  "  <menu id=\"app_menu\"><section><item><attribute name=\"label\">Beenden</attribute></item></section></menu>\n"
  "</interface>\n";

static UiChild *
child_at (UiNode *node, guint index)
{
  return g_ptr_array_index (node->children, index);
}

static void
test_parse (void)
{
  g_autoptr (GError) error = NULL;
  UiDoc *doc = uidoc_parse_string (SAMPLE, -1, &error);
  UiNode *win, *grid, *ok, *spin;
  UiSignal *signal;
  UiProp *title;

  g_assert_no_error (error);
  g_assert_nonnull (doc);
  g_assert_cmpuint (doc->objects->len, ==, 1);
  g_assert_cmpuint (doc->extras->len, ==, 1);  /* <menu> */

  win = g_ptr_array_index (doc->objects, 0);
  title = uiprop_find (win->props, "title");
  g_assert_cmpstr (title->value, ==, "Titel & mehr");
  g_assert_true (title->translatable);

  grid = child_at (win, 0)->node;
  ok = child_at (grid, 0)->node;
  spin = child_at (grid, 1)->node;
  g_assert_cmpstr (ok->id, ==, "ok");
  g_assert_cmpstr (uiprop_find (child_at (grid, 0)->props, "row")->value, ==, "1");
  g_assert_cmpuint (ok->extras->len, ==, 1);   /* <style> */
  g_assert_cmpuint (spin->props->len, ==, 0);  /* Eigenschaft mit Objekt bleibt roh */
  g_assert_cmpuint (spin->extras->len, ==, 1);

  signal = g_ptr_array_index (ok->signals, 0);
  g_assert_cmpstr (signal->handler, ==, "on_ok");
  g_assert_true (signal->swapped);
  g_assert_true (signal->after);

  uidoc_free (doc);
}

static void
test_roundtrip (void)
{
  UiDoc *doc = uidoc_parse_string (SAMPLE, -1, NULL);
  g_autofree char *first = uidoc_to_string (doc, TRUE);
  UiDoc *again = uidoc_parse_string (first, -1, NULL);
  g_autofree char *second = uidoc_to_string (again, TRUE);
  g_autofree char *no_signals = uidoc_to_string (doc, FALSE);

  g_assert_cmpstr (first, ==, second);
  g_assert_nonnull (strstr (first, "<class name=\"suggested-action\"/>"));
  g_assert_nonnull (strstr (first, "<object class=\"GtkAdjustment\">"));
  g_assert_nonnull (strstr (first, "<menu id=\"app_menu\">"));
  g_assert_nonnull (strstr (first, "<layout>"));
  g_assert_nonnull (strstr (first, "swapped=\"yes\""));
  g_assert_null (strstr (no_signals, "<signal"));

  uidoc_free (doc);
  uidoc_free (again);
}

static void
test_parse_errors (void)
{
  g_autoptr (GError) error = NULL;

  g_assert_null (uidoc_parse_string ("<interface><object", -1, &error));
  g_assert_nonnull (error);
  g_clear_error (&error);

  g_assert_null (uidoc_parse_string ("<foo/>", -1, &error));
  g_assert_nonnull (error);
  g_clear_error (&error);

  g_assert_null (uidoc_parse_string ("<interface><object id=\"x\"/></interface>", -1, &error));
  g_assert_nonnull (error);
}

static void
test_identifiers (void)
{
  g_assert_true (ui_is_c_identifier ("btn_ok"));
  g_assert_true (ui_is_c_identifier ("_x1"));
  g_assert_false (ui_is_c_identifier ("1x"));
  g_assert_false (ui_is_c_identifier ("a-b"));
  g_assert_false (ui_is_c_identifier ("int"));
  g_assert_false (ui_is_c_identifier (""));
  g_assert_false (ui_is_c_identifier (NULL));
}

static UiNode *
add (UiDoc *doc, const char *class_name, UiNode *hit, int index)
{
  UiNode *node = catalog_create_node (doc, class_name);
  UiNode *target = g_str_equal (class_name, "GtkWindow") ? NULL
                   : uiedit_container_for (doc, hit != NULL ? hit : uiedit_root (doc));
  const char *message = NULL;

  if (!uiedit_place (doc, node, target, index, FALSE, &message)) {
    uinode_free (node);
    return NULL;
  }
  return node;
}

static void
test_edit_rules (void)
{
  UiDoc *doc = uidoc_new ();
  UiNode *win, *box, *b1, *b2, *label, *scrolled, *text, *grid, *g1, *g2, *g3;
  const char *message = NULL;

  g_assert_null (add (doc, "GtkButton", NULL, -1));  /* ohne Fenster nicht möglich */

  win = add (doc, "GtkWindow", NULL, -1);
  g_assert_nonnull (win);
  g_assert_null (add (doc, "GtkWindow", NULL, -1));  /* nur ein Fenster */

  /* Erstes Element im Fenster -> automatische Box */
  b1 = add (doc, "GtkButton", NULL, -1);
  g_assert_cmpuint (win->children->len, ==, 1);
  box = child_at (win, 0)->node;
  g_assert_cmpstr (box->class_name, ==, "GtkBox");
  g_assert_true (uiedit_container_for (doc, win) == box);

  /* Weitere Elemente landen in der Box, auch per Position */
  b2 = add (doc, "GtkButton", win, -1);
  label = add (doc, "GtkLabel", b1, 0);
  g_assert_cmpuint (box->children->len, ==, 3);
  g_assert_true (child_at (box, 0)->node == label);
  g_assert_cmpstr (b1->id, ==, "button");
  g_assert_cmpstr (b2->id, ==, "button_1");

  /* Verschieben innerhalb derselben Box: Index zählt wie nach dem Entfernen */
  g_assert_true (uiedit_place (doc, label, box, 3, TRUE, &message));
  g_assert_true (child_at (box, 2)->node == label);

  /* Scrollbereich: das Kind kommt direkt hinein, ohne Box */
  scrolled = add (doc, "GtkScrolledWindow", NULL, -1);
  text = catalog_create_node (doc, "GtkTextView");
  g_assert_true (uiedit_place (doc, text, scrolled, -1, FALSE, &message));
  g_assert_true (child_at (scrolled, 0)->node == text);
  g_assert_null (add (doc, "GtkButton", scrolled, -1)); /* nur ein Kind */

  /* Gitter: freie Zellen werden gefüllt, auch nach dem Entfernen */
  grid = add (doc, "GtkGrid", NULL, -1);
  g1 = add (doc, "GtkButton", grid, -1);
  g2 = add (doc, "GtkButton", grid, -1);
  g3 = add (doc, "GtkButton", grid, -1);
  g_assert_cmpstr (uiprop_find (child_at (grid, 1)->props, "column")->value, ==, "1");
  g_assert_cmpstr (uiprop_find (child_at (grid, 2)->props, "row")->value, ==, "1");
  g_assert_true (uidoc_remove_node (doc, g1));
  g1 = add (doc, "GtkLabel", grid, -1);
  g_assert_cmpstr (uiprop_find (child_at (grid, 2)->props, "row")->value, ==, "0");
  g_assert_cmpstr (uiprop_find (child_at (grid, 2)->props, "column")->value, ==, "0");
  (void) g2; (void) g3;

  /* Ungültige Ziele */
  g_assert_false (uiedit_place (doc, box, b2, -1, TRUE, &message));      /* kein Container */
  g_assert_nonnull (message);
  g_assert_false (uiedit_place (doc, box, grid, -1, TRUE, &message));    /* in eigenes Kind */
  g_assert_false (uiedit_place (doc, win, box, -1, TRUE, &message));     /* Fenster in Box */

  /* IDs sind eindeutig */
  g_assert_nonnull (uidoc_find_id (doc, "grid"));
  g_assert_true (uidoc_has_id (doc, "textview"));
  uidoc_free (doc);
}

static void
test_catalog (void)
{
  g_autoptr (GPtrArray) specs = catalog_prop_specs ("GtkButton");
  g_autoptr (GPtrArray) child_specs = catalog_child_specs ("GtkGrid");
  g_autoptr (GPtrArray) none = catalog_child_specs ("GtkBox");
  const PropSpec *first = g_ptr_array_index (specs, 0);

  g_assert_cmpstr (first->name, ==, "label");
  g_assert_cmpuint (child_specs->len, ==, 4);
  g_assert_cmpuint (none->len, ==, 0);
  g_assert_true (catalog_is_container ("GtkBox"));
  g_assert_false (catalog_is_container ("GtkButton"));
  g_assert_null (catalog_class ("GtkNichtDa"));
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/model/parse", test_parse);
  g_test_add_func ("/model/roundtrip", test_roundtrip);
  g_test_add_func ("/model/parse-errors", test_parse_errors);
  g_test_add_func ("/model/identifiers", test_identifiers);
  g_test_add_func ("/model/edit-rules", test_edit_rules);
  g_test_add_func ("/model/catalog", test_catalog);
  return g_test_run ();
}
