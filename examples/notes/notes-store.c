#include "notes-store.h"

#include <glib/gstdio.h>

struct _NotesStore {
  GPtrArray *notes;  /* Note* */
  char *path;
};

static void
note_free (gpointer data)
{
  Note *note = data;

  g_free (note->title);
  g_free (note->body);
  g_free (note);
}

static void
load (NotesStore *store)
{
  g_autoptr (GKeyFile) file = g_key_file_new ();
  g_auto (GStrv) groups = NULL;

  if (store->path == NULL || !g_key_file_load_from_file (file, store->path, G_KEY_FILE_NONE, NULL))
    return;

  groups = g_key_file_get_groups (file, NULL);
  for (char **group = groups; *group != NULL; group++) {
    g_autofree char *title = g_key_file_get_string (file, *group, "title", NULL);
    g_autofree char *body = g_key_file_get_string (file, *group, "body", NULL);

    if (title != NULL)
      notes_store_put (store, title, body != NULL ? body : "");
  }
}

NotesStore *
notes_store_new (const char *path)
{
  NotesStore *store = g_new0 (NotesStore, 1);

  store->notes = g_ptr_array_new_with_free_func (note_free);
  store->path = g_strdup (path);
  load (store);
  return store;
}

void
notes_store_free (NotesStore *store)
{
  if (store == NULL)
    return;

  g_ptr_array_unref (store->notes);
  g_free (store->path);
  g_free (store);
}

gboolean
notes_store_save (NotesStore *store, GError **error)
{
  g_autoptr (GKeyFile) file = g_key_file_new ();
  g_autofree char *dir = NULL;

  if (store->path == NULL)
    return TRUE;

  for (guint i = 0; i < store->notes->len; i++) {
    Note *note = g_ptr_array_index (store->notes, i);
    g_autofree char *group = g_strdup_printf ("note%u", i);

    g_key_file_set_string (file, group, "title", note->title);
    g_key_file_set_string (file, group, "body", note->body);
  }

  dir = g_path_get_dirname (store->path);
  g_mkdir_with_parents (dir, 0700);
  return g_key_file_save_to_file (file, store->path, error);
}

guint
notes_store_count (NotesStore *store)
{
  return store->notes->len;
}

const Note *
notes_store_get (NotesStore *store, guint index)
{
  return index < store->notes->len ? g_ptr_array_index (store->notes, index) : NULL;
}

int
notes_store_find (NotesStore *store, const char *title)
{
  for (guint i = 0; i < store->notes->len; i++) {
    Note *note = g_ptr_array_index (store->notes, i);

    if (g_str_equal (note->title, title))
      return (int) i;
  }
  return -1;
}

guint
notes_store_put (NotesStore *store, const char *title, const char *body)
{
  int index = notes_store_find (store, title);
  Note *note;

  if (index >= 0) {
    note = g_ptr_array_index (store->notes, index);
    g_free (note->body);
    note->body = g_strdup (body);
    return (guint) index;
  }

  note = g_new0 (Note, 1);
  note->title = g_strdup (title);
  note->body = g_strdup (body);
  g_ptr_array_add (store->notes, note);
  return store->notes->len - 1;
}

void
notes_store_remove (NotesStore *store, guint index)
{
  if (index < store->notes->len)
    g_ptr_array_remove_index (store->notes, index);
}

char *
notes_store_default_path (void)
{
  return g_build_filename (g_get_user_data_dir (), "gtkb-notes", "notes.ini", NULL);
}
