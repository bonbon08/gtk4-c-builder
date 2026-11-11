/*
 * Tests für den Code-Generator und die GTK-Introspektion (ohne Display)
 */

#include <string.h>
#include <glib.h>
#include "uitree.h"
#include "codegen.h"
#include "gtkintro.h"

static const CodegenOptions OPTIONS = { "demo", "Demo", NULL, "demo.ui" };

static gboolean
generate (const char *xml, char **header, char **source, GError **error)
{
  UiDoc *doc = uidoc_parse_string (xml, -1, error);
  gboolean ok;

  g_assert_nonnull (doc);
  ok = codegen_generate (doc, &OPTIONS, header, source, NULL, error);
  uidoc_free (doc);
  return ok;
}

#define UI(body) "<interface><object class=\"GtkWindow\" id=\"win\"><child>" body "</child></object></interface>"

static void
test_basic (void)
{
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  g_autoptr (GError) error = NULL;

  g_assert_true (generate (UI ("<object class=\"GtkBox\" id=\"box\">"
                               "<child><object class=\"GtkButton\" id=\"ok\">"
                               "<signal name=\"clicked\" handler=\"on_ok\"/></object></child>"
                               "<child><object class=\"GtkSwitch\" id=\"sw\">"
                               "<signal name=\"state-set\" handler=\"on_state\" after=\"yes\"/>"
                               "<signal name=\"notify::active\" handler=\"on_active\" swapped=\"yes\"/>"
                               "</object></child></object>"),
                           &header, &source, &error));
  g_assert_no_error (error);

  g_assert_nonnull (strstr (header, "struct _Demo {"));
  g_assert_nonnull (strstr (header, "  GtkButton *ok;"));
  g_assert_nonnull (strstr (header, "gpointer user_data;"));
  g_assert_nonnull (strstr (header, "Demo *demo_new (void);"));
  g_assert_nonnull (strstr (header, "void on_ok (GtkButton *self, Demo *ui);"));
  g_assert_nonnull (strstr (header, "gboolean on_state (GtkSwitch *self, gboolean arg1, Demo *ui);"));
  g_assert_nonnull (strstr (header, "void on_active (Demo *ui, GParamSpec *arg1, GtkSwitch *self);"));

  g_assert_nonnull (strstr (source, "g_signal_connect_data (ui->ok, \"clicked\", G_CALLBACK (on_ok), ui, NULL, 0);"));
  g_assert_nonnull (strstr (source, "G_CONNECT_AFTER);"));
  g_assert_nonnull (strstr (source, "G_CONNECT_SWAPPED);"));
  g_assert_null (strstr (source, "<signal"));   /* Signale verbindet der Code selbst */
}

static void
expect_error (const char *xml, const char *fragment)
{
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  g_autoptr (GError) error = NULL;

  g_assert_false (generate (xml, &header, &source, &error));
  g_assert_nonnull (error);
  if (strstr (error->message, fragment) == NULL)
    g_error ("Fehlermeldung '%s' enthält nicht '%s'", error->message, fragment);
}

static void
test_errors (void)
{
  expect_error (UI ("<object class=\"GtkBox\" id=\"win\"/>"), "mehrfach");
  expect_error (UI ("<object class=\"GtkButton\" id=\"int\"/>"), "C-Bezeichner");
  expect_error (UI ("<object class=\"GtkButton\" id=\"b\"><signal name=\"gibtsnicht\" handler=\"h\"/></object>"),
                "kein Signal");
  expect_error (UI ("<object class=\"GtkButton\"><signal name=\"clicked\" handler=\"h\"/></object>"),
                "braucht eine ID");
  expect_error (UI ("<object class=\"GtkButton\" id=\"b\"><signal name=\"clicked\" handler=\"a-b\"/></object>"),
                "Handler");
  expect_error (UI ("<object class=\"GtkBox\" id=\"x\">"
                    "<child><object class=\"GtkButton\" id=\"b\"><signal name=\"clicked\" handler=\"h\"/></object></child>"
                    "<child><object class=\"GtkSwitch\" id=\"s\"><signal name=\"state-set\" handler=\"h\"/></object></child>"
                    "</object>"),
                "unterschiedlicher Signatur");
  expect_error (UI ("<object class=\"GtkGibtsNicht\" id=\"x\"/>"), "Unbekannte Klasse");
}

static void
test_names (void)
{
  g_autofree char *prefix = codegen_default_prefix ("Main-Window.ui");
  g_autofree char *type = codegen_default_type (prefix);
  g_autofree char *digits = codegen_default_prefix ("9lives.ui");

  g_assert_cmpstr (prefix, ==, "main_window");
  g_assert_cmpstr (type, ==, "MainWindow");
  g_assert_cmpstr (digits, ==, "_9lives");
}

static void
test_introspection (void)
{
  g_autoptr (GPtrArray) signals = gtkintro_list_signals ("GtkButton");
  g_autofree char *signature = gtkintro_signal_signature ("GtkWindow", "close-request", NULL);
  g_autofree char *type = NULL;

  g_assert_true (g_ptr_array_find_with_equal_func (signals, "clicked", g_str_equal, NULL));
  g_assert_true (g_ptr_array_find_with_equal_func (signals, "destroy", g_str_equal, NULL)); /* von GtkWidget */
  g_assert_cmpstr (signature, ==, "gboolean (GtkWindow *self, gpointer user_data)");
  g_assert_true (gtkintro_property_type ("GtkLabel", "label", &type));
  g_assert_cmpstr (type, ==, "gchararray");
  g_assert_false (gtkintro_property_type ("GtkLabel", "lable", NULL));
  g_assert_false (gtkintro_class_exists ("GtkGibtsNicht"));
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/codegen/basic", test_basic);
  g_test_add_func ("/codegen/errors", test_errors);
  g_test_add_func ("/codegen/names", test_names);
  g_test_add_func ("/codegen/introspection", test_introspection);
  return g_test_run ();
}
