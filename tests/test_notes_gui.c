/*
 * GUI-Test der Notizen-App: bedient die erzeugte Oberfläche über ihre Signale
 * (braucht ein Display; run-gui.sh stellt ein Broadway-Display bereit)
 */

#include <glib/gstdio.h>
#include "notes-app.h"

static void
set_body (NotesApp *app, const char *text)
{
  gtk_text_buffer_set_text (gtk_text_view_get_buffer (app->ui->text_body), text, -1);
}

static char *
get_body (NotesApp *app)
{
  GtkTextBuffer *buffer = gtk_text_view_get_buffer (app->ui->text_body);
  GtkTextIter start, end;

  gtk_text_buffer_get_bounds (buffer, &start, &end);
  return gtk_text_buffer_get_text (buffer, &start, &end, FALSE);
}

static guint
row_count (NotesApp *app)
{
  guint n = 0;

  while (gtk_list_box_get_row_at_index (app->ui->list_notes, n) != NULL)
    n++;
  return n;
}

static void
test_notes_flow (void)
{
  g_autofree char *dir = g_dir_make_tmp ("gtkb-notes-gui-XXXXXX", NULL);
  g_autofree char *path = g_build_filename (dir, "notes.ini", NULL);
  NotesApp *app = notes_app_new (NULL, path);
  NotesStore *reloaded;
  g_autofree char *body = NULL;

  /* Ohne Titel wird nichts gespeichert */
  g_signal_emit_by_name (app->ui->btn_save, "clicked");
  g_assert_cmpuint (notes_store_count (app->store), ==, 0);
  g_assert_cmpstr (gtk_label_get_text (app->ui->lbl_status), ==, "Bitte einen Titel eingeben");

  /* Speichern über den Knopf und über Enter im Titelfeld */
  gtk_editable_set_text (GTK_EDITABLE (app->ui->entry_title), "Einkauf");
  set_body (app, "Milch");
  g_signal_emit_by_name (app->ui->btn_save, "clicked");
  g_assert_cmpuint (notes_store_count (app->store), ==, 1);
  g_assert_true (gtk_widget_get_sensitive (GTK_WIDGET (app->ui->btn_delete)));

  g_signal_emit_by_name (app->ui->btn_new, "clicked");
  g_assert_cmpstr (gtk_editable_get_text (GTK_EDITABLE (app->ui->entry_title)), ==, "");
  g_assert_false (gtk_widget_get_sensitive (GTK_WIDGET (app->ui->btn_delete)));

  gtk_editable_set_text (GTK_EDITABLE (app->ui->entry_title), "Ideen");
  set_body (app, "GTK-Builder testen");
  g_signal_emit_by_name (app->ui->entry_title, "activate");
  g_assert_cmpuint (notes_store_count (app->store), ==, 2);
  g_assert_cmpuint (row_count (app), ==, 2);

  /* Auswahl in der Liste lädt die Notiz */
  gtk_list_box_select_row (app->ui->list_notes, gtk_list_box_get_row_at_index (app->ui->list_notes, 0));
  g_assert_cmpstr (gtk_editable_get_text (GTK_EDITABLE (app->ui->entry_title)), ==, "Einkauf");
  body = get_body (app);
  g_assert_cmpstr (body, ==, "Milch");

  /* Umbenennen ersetzt die Notiz statt eine neue anzulegen */
  gtk_editable_set_text (GTK_EDITABLE (app->ui->entry_title), "Einkaufsliste");
  g_signal_emit_by_name (app->ui->btn_save, "clicked");
  g_assert_cmpuint (notes_store_count (app->store), ==, 2);
  g_assert_cmpint (notes_store_find (app->store, "Einkauf"), ==, -1);

  /* Löschen */
  g_signal_emit_by_name (app->ui->btn_delete, "clicked");
  g_assert_cmpuint (notes_store_count (app->store), ==, 1);
  g_assert_cmpuint (row_count (app), ==, 1);

  /* Alles wurde gespeichert */
  reloaded = notes_store_new (path);
  g_assert_cmpuint (notes_store_count (reloaded), ==, 1);
  g_assert_cmpstr (notes_store_get (reloaded, 0)->title, ==, "Ideen");

  notes_store_free (reloaded);
  notes_app_free (app);
  g_remove (path);
}

int
main (int argc, char **argv)
{
  if (!gtk_init_check ()) {
    g_printerr ("Kein Display – Test übersprungen\n");
    return 77;
  }

  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/notes/gui-flow", test_notes_flow);
  return g_test_run ();
}
