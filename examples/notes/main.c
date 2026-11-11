/*
 * Notizen – Beispiel-App für gtk4-c-builder
 *
 * Die Oberfläche wurde mit dem MCP-Server erzeugt (create-ui-with-mcp.py),
 * der C-Code dazu entsteht beim Bauen mit gtkbgen.
 */

#include "notes-app.h"

static void
on_activate (GtkApplication *application, gpointer data)
{
  NotesApp *app = g_object_get_data (G_OBJECT (application), "notes-app");

  if (app == NULL) {
    g_autofree char *path = notes_store_default_path ();

    app = notes_app_new (application, path);
    g_object_set_data_full (G_OBJECT (application), "notes-app", app, (GDestroyNotify) notes_app_free);
  }
  gtk_window_present (app->ui->main_window);
}

int
main (int argc, char **argv)
{
  g_autoptr (GtkApplication) application = gtk_application_new ("io.github.bonbon08.GtkbNotes",
                                                                G_APPLICATION_DEFAULT_FLAGS);

  g_signal_connect (application, "activate", G_CALLBACK (on_activate), NULL);
  return g_application_run (G_APPLICATION (application), argc, argv);
}
