#include "codegen.h"

#include <string.h>
#include <glib/gstdio.h>
#include "gtkintro.h"

#define CODEGEN_ERROR (g_quark_from_static_string ("codegen-error"))

typedef struct {
  char *handler;
  char *prototype;
} Handler;

static void
handler_free (gpointer data)
{
  Handler *h = data;

  g_free (h->handler);
  g_free (h->prototype);
  g_free (h);
}

char *
codegen_default_prefix (const char *basename)
{
  g_autofree char *stem = g_strdup (basename);
  GString *s = g_string_new (NULL);
  char *dot = strrchr (stem, '.');

  if (dot != NULL)
    *dot = '\0';

  for (const char *p = stem; *p; p++)
    g_string_append_c (s, g_ascii_isalnum (*p) ? g_ascii_tolower (*p) : '_');

  if (s->len == 0 || g_ascii_isdigit (s->str[0]))
    g_string_prepend_c (s, '_');

  return g_string_free (s, FALSE);
}

char *
codegen_default_type (const char *prefix)
{
  g_auto (GStrv) parts = g_strsplit (prefix, "_", -1);
  GString *s = g_string_new (NULL);

  for (char **p = parts; *p; p++) {
    g_autofree char *part = NULL;

    if ((*p)[0] == '\0')
      continue;
    part = g_strdup (*p);
    part[0] = g_ascii_toupper (part[0]);
    g_string_append (s, part);
  }

  return g_string_free (s, FALSE);
}

/* XML als C-String-Literale, eine Zeile pro Literal */
static void
append_c_literal (GString *s, const char *text)
{
  g_auto (GStrv) lines = g_strsplit (text, "\n", -1);

  for (char **line = lines; *line; line++) {
    if (line[1] == NULL && (*line)[0] == '\0')
      break;

    g_string_append (s, "  \"");
    for (const char *p = *line; *p; p++) {
      if (*p == '\\' || *p == '"')
        g_string_append_c (s, '\\');
      if (*p == '?' && p[1] == '?') {
        /* Trigraphen vermeiden */
        g_string_append (s, "?\"\"");
        continue;
      }
      g_string_append_c (s, *p);
    }
    g_string_append (s, "\\n\"\n");
  }
}

static gboolean
validate (const UiDoc *doc, const CodegenOptions *options,
          GPtrArray *fields, GPtrArray *handlers, GError **error)
{
  g_autoptr (GPtrArray) nodes = uidoc_all_nodes (doc);
  g_autoptr (GHashTable) seen = g_hash_table_new (g_str_hash, g_str_equal);

  if (!ui_is_c_identifier (options->prefix) || !ui_is_c_identifier (options->type_name)) {
    g_set_error (error, CODEGEN_ERROR, 0,
                 "Präfix und Typname müssen gültige C-Bezeichner sein (Präfix: '%s', Typ: '%s')",
                 options->prefix, options->type_name);
    return FALSE;
  }

  for (guint i = 0; i < nodes->len; i++) {
    UiNode *node = g_ptr_array_index (nodes, i);
    gboolean has_id = node->id != NULL && node->id[0] != '\0';

    if (!gtkintro_class_exists (node->class_name)) {
      g_set_error (error, CODEGEN_ERROR, 0, "Unbekannte Klasse '%s'%s%s", node->class_name,
                   has_id ? " bei " : "", has_id ? node->id : "");
      return FALSE;
    }

    if (has_id) {
      if (!ui_is_c_identifier (node->id) || g_str_equal (node->id, "builder")) {
        g_set_error (error, CODEGEN_ERROR, 0,
                     "ID '%s' ist kein gültiger C-Bezeichner (oder reserviert)", node->id);
        return FALSE;
      }
      if (g_hash_table_contains (seen, node->id)) {
        g_set_error (error, CODEGEN_ERROR, 0, "ID '%s' kommt mehrfach vor", node->id);
        return FALSE;
      }
      g_hash_table_add (seen, node->id);
      g_ptr_array_add (fields, node);
    }

    for (guint j = 0; j < node->signals->len; j++) {
      UiSignal *signal = g_ptr_array_index (node->signals, j);
      g_autofree char *prototype = NULL;
      Handler *known = NULL;

      if (signal->name[0] == '\0' || signal->handler[0] == '\0')
        continue;

      if (!has_id) {
        g_set_error (error, CODEGEN_ERROR, 0,
                     "Ein %s mit Signal '%s' braucht eine ID", node->class_name, signal->name);
        return FALSE;
      }
      if (!ui_is_c_identifier (signal->handler)) {
        g_set_error (error, CODEGEN_ERROR, 0,
                     "Handler '%s' ist kein gültiger C-Bezeichner", signal->handler);
        return FALSE;
      }

      prototype = gtkintro_handler_prototype (node->class_name, signal->name, signal->swapped,
                                              options->type_name, signal->handler, error);
      if (prototype == NULL)
        return FALSE;

      for (guint k = 0; k < handlers->len && known == NULL; k++) {
        Handler *h = g_ptr_array_index (handlers, k);

        if (g_str_equal (h->handler, signal->handler))
          known = h;
      }

      if (known == NULL) {
        Handler *h = g_new0 (Handler, 1);

        h->handler = g_strdup (signal->handler);
        h->prototype = g_steal_pointer (&prototype);
        g_ptr_array_add (handlers, h);
      } else if (!g_str_equal (known->prototype, prototype)) {
        g_set_error (error, CODEGEN_ERROR, 0,
                     "Handler '%s' wird für Signale mit unterschiedlicher Signatur benutzt:\n  %s\n  %s",
                     signal->handler, known->prototype, prototype);
        return FALSE;
      }
    }
  }

  return TRUE;
}

static const char *
connect_flags (const UiSignal *signal)
{
  if (signal->after && signal->swapped)
    return "G_CONNECT_AFTER | G_CONNECT_SWAPPED";
  if (signal->after)
    return "G_CONNECT_AFTER";
  if (signal->swapped)
    return "G_CONNECT_SWAPPED";
  return "0";
}

gboolean
codegen_generate (const UiDoc *doc, const CodegenOptions *options,
                  char **header_out, char **source_out, GPtrArray **prototypes_out,
                  GError **error)
{
  g_autoptr (GPtrArray) fields = g_ptr_array_new ();
  g_autoptr (GPtrArray) handlers = g_ptr_array_new_with_free_func (handler_free);
  g_autofree char *upper = NULL;
  g_autofree char *xml = NULL;
  g_autofree char *origin = NULL;
  const char *prefix = options->prefix;
  const char *type = options->type_name;
  GString *header;
  GString *source;

  if (!validate (doc, options, fields, handlers, error))
    return FALSE;

  upper = g_ascii_strup (prefix, -1);
  origin = options->source_name != NULL
    ? g_strdup_printf ("Generiert von gtkbgen aus %s – nicht von Hand bearbeiten.", options->source_name)
    : g_strdup ("Generiert von gtkbgen – nicht von Hand bearbeiten.");

  /* ---- Header ---- */
  header = g_string_new (NULL);
  g_string_append_printf (header,
    "/* %s */\n"
    "#ifndef %s_H\n"
    "#define %s_H\n"
    "\n"
    "#include <gtk/gtk.h>\n"
    "\n"
    "G_BEGIN_DECLS\n"
    "\n"
    "typedef struct _%s %s;\n"
    "\n"
    "struct _%s {\n"
    "  GtkBuilder *builder;\n"
    "  gpointer user_data;  /* frei für eigene Daten, z. B. den Zustand der Anwendung */\n"
    "\n",
    origin, upper, upper, type, type, type);

  for (guint i = 0; i < fields->len; i++) {
    UiNode *node = g_ptr_array_index (fields, i);
    g_string_append_printf (header, "  %s *%s;\n", node->class_name, node->id);
  }

  g_string_append_printf (header,
    "};\n"
    "\n"
    "/* Lädt die Oberfläche und verbindet alle Signale. Freigeben mit %s_free(). */\n"
    "%s *%s_new (void);\n"
    "/* Schließt die Fenster der Oberfläche und gibt alles frei. */\n"
    "void %s_free (%s *ui);\n",
    prefix, type, prefix, prefix, type);

  if (handlers->len > 0) {
    g_string_append (header,
      "\n"
      "/* Signal-Handler – diese Funktionen musst du in deinem Code implementieren. */\n");
    for (guint i = 0; i < handlers->len; i++) {
      Handler *h = g_ptr_array_index (handlers, i);
      g_string_append_printf (header, "%s;\n", h->prototype);
    }
  }

  g_string_append_printf (header,
    "\n"
    "G_END_DECLS\n"
    "\n"
    "#endif /* %s_H */\n",
    upper);

  /* ---- Quelltext ---- */
  source = g_string_new (NULL);
  g_string_append_printf (source,
    "/* %s */\n"
    "#include \"%s.h\"\n"
    "\n"
    "static const char %s_UI[] =\n",
    origin, prefix, upper);

  /* Signale verbindet der Code selbst, damit die Handler die Struktur bekommen */
  xml = uidoc_to_string (doc, FALSE);
  append_c_literal (source, xml);
  g_string_append (source, ";\n");

  g_string_append_printf (source,
    "\n"
    "%s *\n"
    "%s_new (void)\n"
    "{\n"
    "  %s *ui = g_new0 (%s, 1);\n"
    "  GError *error = NULL;\n"
    "\n"
    "  ui->builder = gtk_builder_new ();\n"
    "  if (!gtk_builder_add_from_string (ui->builder, %s_UI, -1, &error))\n"
    "    g_error (\"%s: Oberfläche konnte nicht geladen werden: %%s\", error->message);\n"
    "\n",
    type, prefix, type, type, upper, prefix);

  for (guint i = 0; i < fields->len; i++) {
    UiNode *node = g_ptr_array_index (fields, i);
    g_string_append_printf (source,
      "  ui->%s = (%s *) gtk_builder_get_object (ui->builder, \"%s\");\n",
      node->id, node->class_name, node->id);
  }

  if (handlers->len > 0)
    g_string_append_c (source, '\n');
  for (guint i = 0; i < fields->len; i++) {
    UiNode *node = g_ptr_array_index (fields, i);

    for (guint j = 0; j < node->signals->len; j++) {
      UiSignal *signal = g_ptr_array_index (node->signals, j);

      if (signal->name[0] == '\0' || signal->handler[0] == '\0')
        continue;
      g_string_append_printf (source,
        "  g_signal_connect_data (ui->%s, \"%s\", G_CALLBACK (%s), ui, NULL, %s);\n",
        node->id, signal->name, signal->handler, connect_flags (signal));
    }
  }

  g_string_append_printf (source,
    "\n"
    "  return ui;\n"
    "}\n"
    "\n"
    "void\n"
    "%s_free (%s *ui)\n"
    "{\n"
    "  GSList *objects;\n"
    "\n"
    "  if (ui == NULL)\n"
    "    return;\n"
    "\n"
    "  objects = gtk_builder_get_objects (ui->builder);\n"
    "  for (GSList *l = objects; l != NULL; l = l->next) {\n"
    "    if (GTK_IS_WINDOW (l->data))\n"
    "      gtk_window_destroy (GTK_WINDOW (l->data));\n"
    "  }\n"
    "  g_slist_free (objects);\n"
    "\n"
    "  g_object_unref (ui->builder);\n"
    "  g_free (ui);\n"
    "}\n",
    prefix, type);

  if (prototypes_out != NULL) {
    *prototypes_out = g_ptr_array_new_with_free_func (g_free);
    for (guint i = 0; i < handlers->len; i++) {
      Handler *h = g_ptr_array_index (handlers, i);
      g_ptr_array_add (*prototypes_out, g_strdup (h->prototype));
    }
  }

  *header_out = g_string_free (header, FALSE);
  *source_out = g_string_free (source, FALSE);
  return TRUE;
}

gboolean
codegen_write (const UiDoc *doc, const CodegenOptions *options, GError **error)
{
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  g_autofree char *header_name = NULL;
  g_autofree char *source_name = NULL;
  g_autofree char *header_path = NULL;
  g_autofree char *source_path = NULL;
  const char *out_dir = options->out_dir ? options->out_dir : ".";

  if (!codegen_generate (doc, options, &header, &source, NULL, error))
    return FALSE;

  if (g_mkdir_with_parents (out_dir, 0755) != 0) {
    g_set_error (error, CODEGEN_ERROR, 0, "Verzeichnis '%s' kann nicht angelegt werden", out_dir);
    return FALSE;
  }

  header_name = g_strdup_printf ("%s.h", options->prefix);
  source_name = g_strdup_printf ("%s.c", options->prefix);
  header_path = g_build_filename (out_dir, header_name, NULL);
  source_path = g_build_filename (out_dir, source_name, NULL);

  return g_file_set_contents (header_path, header, -1, error)
         && g_file_set_contents (source_path, source, -1, error);
}
