/*
 * Notizen-Speicher: Liste von Notizen, gespeichert als Schlüsseldatei
 */

#ifndef NOTES_STORE_H
#define NOTES_STORE_H

#include <glib.h>

typedef struct {
  char *title;
  char *body;
} Note;

typedef struct _NotesStore NotesStore;

/* Lädt path, falls vorhanden. Mit path == NULL wird nichts gespeichert. */
NotesStore *notes_store_new    (const char *path);
void        notes_store_free   (NotesStore *store);
gboolean    notes_store_save   (NotesStore *store, GError **error);

guint       notes_store_count  (NotesStore *store);
const Note *notes_store_get    (NotesStore *store, guint index);
int         notes_store_find   (NotesStore *store, const char *title);
/* Legt eine Notiz an oder ersetzt die mit gleichem Titel; gibt ihren Index zurück */
guint       notes_store_put    (NotesStore *store, const char *title, const char *body);
void        notes_store_remove (NotesStore *store, guint index);

/* Standardort: ~/.local/share/gtkb-notes/notes.ini */
char       *notes_store_default_path (void);

#endif
