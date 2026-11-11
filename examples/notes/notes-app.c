/*
 * Logik der Notizen-App. Die Oberfläche (Fenster, Knöpfe, Liste) kommt
 * aus notes.ui; hier stehen nur die Handler, deren Prototypen gtkbgen in
 * notes.h erzeugt hat.
 */

#include "notes-app.h"

static void
set_status (NotesApp *app, const char *text)
{
  gtk_label_set_text (app->ui->lbl_status, text);
}

static char *
body_text (NotesApp *app)
{
  GtkTextBuffer *buffer = gtk_text_view_get_buffer (app->ui->text_body);
  GtkTextIter start, end;

  gtk_text_buffer_get_bounds (buffer, &start, &end);
  return gtk_text_buffer_get_text (buffer, &start, &end, FALSE);
}

static void
show_note (NotesApp *app, int index)
{
  const Note *note = index >= 0 ? notes_store_get (app->store, index) : NULL;

  app->current = note != NULL ? index : -1;
  gtk_editable_set_text (GTK_EDITABLE (app->ui->entry_title), note != NULL ? note->title : "");
  gtk_text_buffer_set_text (gtk_text_view_get_buffer (app->ui->text_body), note != NULL ? note->body : "", -1);
  gtk_widget_set_sensitive (GTK_WIDGET (app->ui->btn_delete), note != NULL);
}

static void
refresh_list (NotesApp *app)
{
  app->filling = TRUE;
  gtk_list_box_remove_all (app->ui->list_notes);

  for (guint i = 0; i < notes_store_count (app->store); i++) {
    GtkWidget *label = gtk_label_new (notes_store_get (app->store, i)->title);

    gtk_label_set_xalign (GTK_LABEL (label), 0);
    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_widget_set_margin_start (label, 8);
    gtk_widget_set_margin_end (label, 8);
    gtk_widget_set_margin_top (label, 6);
    gtk_widget_set_margin_bottom (label, 6);
    gtk_list_box_append (app->ui->list_notes, label);
  }

  if (app->current >= 0)
    gtk_list_box_select_row (app->ui->list_notes,
                             gtk_list_box_get_row_at_index (app->ui->list_notes, app->current));
  app->filling = FALSE;
}

static void
save_store (NotesApp *app, const char *success)
{
  g_autoptr (GError) error = NULL;

  if (!notes_store_save (app->store, &error)) {
    g_autofree char *text = g_strdup_printf ("Fehler beim Speichern: %s", error->message);
    set_status (app, text);
    return;
  }
  set_status (app, success);
}

static void
save_current (NotesApp *app)
{
  g_autofree char *title = g_strstrip (g_strdup (gtk_editable_get_text (GTK_EDITABLE (app->ui->entry_title))));
  g_autofree char *body = body_text (app);
  guint index;

  if (title[0] == '\0') {
    set_status (app, "Bitte einen Titel eingeben");
    gtk_widget_grab_focus (GTK_WIDGET (app->ui->entry_title));
    return;
  }

  /* Wurde der Titel einer bestehenden Notiz geändert, wird sie umbenannt */
  if (app->current >= 0 && notes_store_find (app->store, title) < 0)
    notes_store_remove (app->store, app->current);

  index = notes_store_put (app->store, title, body);
  app->current = (int) index;
  refresh_list (app);
  gtk_widget_set_sensitive (GTK_WIDGET (app->ui->btn_delete), TRUE);
  save_store (app, "Gespeichert");
}

/* ---------- Signal-Handler (Prototypen in notes.h) ---------- */

void
on_save_clicked (GtkButton *self, Notes *ui)
{
  save_current (ui->user_data);
}

void
on_title_activate (GtkEntry *self, Notes *ui)
{
  save_current (ui->user_data);
}

void
on_new_clicked (GtkButton *self, Notes *ui)
{
  NotesApp *app = ui->user_data;

  gtk_list_box_unselect_all (ui->list_notes);
  show_note (app, -1);
  set_status (app, "Neue Notiz");
  gtk_widget_grab_focus (GTK_WIDGET (ui->entry_title));
}

void
on_delete_clicked (GtkButton *self, Notes *ui)
{
  NotesApp *app = ui->user_data;

  if (app->current < 0)
    return;

  notes_store_remove (app->store, app->current);
  show_note (app, -1);
  refresh_list (app);
  save_store (app, "Gelöscht");
}

void
on_note_selected (GtkListBox *self, GtkListBoxRow *row, Notes *ui)
{
  NotesApp *app = ui->user_data;

  if (app->filling)
    return;
  show_note (app, row != NULL ? gtk_list_box_row_get_index (row) : -1);
}

/* ---------- Aufbau ---------- */

NotesApp *
notes_app_new (GtkApplication *application, const char *store_path)
{
  NotesApp *app = g_new0 (NotesApp, 1);
  g_autofree char *status = NULL;

  app->ui = notes_new ();
  app->ui->user_data = app;
  app->store = notes_store_new (store_path);
  app->current = -1;

  if (application != NULL)
    gtk_window_set_application (app->ui->main_window, application);

  refresh_list (app);
  show_note (app, -1);
  status = g_strdup_printf ("%u Notiz(en)", notes_store_count (app->store));
  set_status (app, status);
  return app;
}

void
notes_app_free (NotesApp *app)
{
  if (app == NULL)
    return;

  notes_free (app->ui);
  notes_store_free (app->store);
  g_free (app);
}
