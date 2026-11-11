/*
 * Tests für den Speicher der Notizen-App (ohne Display)
 */

#include <glib.h>
#include <glib/gstdio.h>
#include "notes-store.h"

static void
test_store (void)
{
  g_autoptr (GError) error = NULL;
  g_autofree char *dir = g_dir_make_tmp ("gtkb-notes-XXXXXX", &error);
  g_autofree char *path = g_build_filename (dir, "sub", "notes.ini", NULL);
  NotesStore *store = notes_store_new (path);
  NotesStore *loaded;

  g_assert_no_error (error);
  g_assert_cmpuint (notes_store_count (store), ==, 0);

  g_assert_cmpuint (notes_store_put (store, "Einkauf", "Milch"), ==, 0);
  g_assert_cmpuint (notes_store_put (store, "Ideen", "Mehr Tests\n= und Sonderzeichen [x]"), ==, 1);
  g_assert_cmpuint (notes_store_put (store, "Einkauf", "Milch, Brot"), ==, 0);  /* ersetzt */
  g_assert_cmpuint (notes_store_count (store), ==, 2);
  g_assert_cmpstr (notes_store_get (store, 0)->body, ==, "Milch, Brot");
  g_assert_cmpint (notes_store_find (store, "Ideen"), ==, 1);
  g_assert_cmpint (notes_store_find (store, "Fehlt"), ==, -1);
  g_assert_null (notes_store_get (store, 5));

  g_assert_true (notes_store_save (store, &error));
  g_assert_no_error (error);

  loaded = notes_store_new (path);
  g_assert_cmpuint (notes_store_count (loaded), ==, 2);
  g_assert_cmpstr (notes_store_get (loaded, 1)->body, ==, "Mehr Tests\n= und Sonderzeichen [x]");

  notes_store_remove (loaded, 0);
  g_assert_cmpuint (notes_store_count (loaded), ==, 1);
  g_assert_cmpstr (notes_store_get (loaded, 0)->title, ==, "Ideen");

  notes_store_free (store);
  notes_store_free (loaded);
  g_remove (path);
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/notes/store", test_store);
  return g_test_run ();
}
