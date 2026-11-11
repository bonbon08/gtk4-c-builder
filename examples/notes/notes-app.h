/*
 * Notizen-App: verbindet die erzeugte Oberfläche (notes.h) mit dem Speicher
 */

#ifndef NOTES_APP_H
#define NOTES_APP_H

#include <gtk/gtk.h>
#include "notes.h"        /* von gtkbgen aus notes.ui erzeugt */
#include "notes-store.h"

typedef struct {
  Notes *ui;
  NotesStore *store;
  int current;            /* Index der angezeigten Notiz, -1 = neue Notiz */
  gboolean filling;       /* Liste wird gerade neu aufgebaut */
} NotesApp;

/* store_path == NULL: nur im Speicher, nichts wird geschrieben */
NotesApp *notes_app_new  (GtkApplication *application, const char *store_path);
void      notes_app_free (NotesApp *app);

#endif
