/*
 * gtkbgen – erzeugt aus einer GtkBuilder-.ui-Datei einen C-Header und eine C-Datei
 *
 *   gtkbgen [-o DIR] [-p PRÄFIX] [-t TYP] DATEI.ui
 */

#include <stdio.h>
#include <glib.h>
#include "uitree.h"
#include "codegen.h"

static char *opt_out_dir = NULL;
static char *opt_prefix = NULL;
static char *opt_type = NULL;
static gboolean opt_quiet = FALSE;

static GOptionEntry entries[] = {
  { "output-dir", 'o', 0, G_OPTION_ARG_FILENAME, &opt_out_dir,
    "Ausgabeverzeichnis (Standard: aktuelles Verzeichnis)", "DIR" },
  { "prefix", 'p', 0, G_OPTION_ARG_STRING, &opt_prefix,
    "Präfix für Dateien und Funktionen (Standard: aus dem Dateinamen)", "NAME" },
  { "type", 't', 0, G_OPTION_ARG_STRING, &opt_type,
    "Name der erzeugten Struktur (Standard: aus dem Präfix)", "NAME" },
  { "quiet", 'q', 0, G_OPTION_ARG_NONE, &opt_quiet,
    "Keine Ausgabe außer Fehlern", NULL },
  { NULL, 0, 0, 0, NULL, NULL, NULL }
};

int
main (int argc, char **argv)
{
  g_autoptr (GOptionContext) context = g_option_context_new ("DATEI.ui");
  g_autoptr (GError) error = NULL;
  g_autofree char *basename = NULL;
  g_autofree char *prefix = NULL;
  g_autofree char *type = NULL;
  g_autofree char *header = NULL;
  g_autofree char *source = NULL;
  g_autoptr (GPtrArray) prototypes = NULL;
  UiDoc *doc;
  CodegenOptions options = { 0 };
  int status = 0;

  g_option_context_set_summary (context,
    "Erzeugt aus einer GtkBuilder-.ui-Datei PRÄFIX.h und PRÄFIX.c.\n"
    "Der Header enthält eine Struktur mit allen Elementen mit ID,\n"
    "PRÄFIX_new()/PRÄFIX_free() und die Prototypen der Signal-Handler.");
  g_option_context_add_main_entries (context, entries, NULL);

  if (!g_option_context_parse (context, &argc, &argv, &error)) {
    fprintf (stderr, "gtkbgen: %s\n", error->message);
    return 2;
  }

  if (argc != 2) {
    g_autofree char *help = g_option_context_get_help (context, TRUE, NULL);
    fprintf (stderr, "%s", help);
    return 2;
  }

  doc = uidoc_parse_file (argv[1], &error);
  if (doc == NULL) {
    fprintf (stderr, "gtkbgen: %s: %s\n", argv[1], error->message);
    return 1;
  }

  basename = g_path_get_basename (argv[1]);
  prefix = opt_prefix ? g_strdup (opt_prefix) : codegen_default_prefix (basename);
  type = opt_type ? g_strdup (opt_type) : codegen_default_type (prefix);

  options.prefix = prefix;
  options.type_name = type;
  options.out_dir = opt_out_dir ? opt_out_dir : ".";
  options.source_name = basename;

  if (!codegen_generate (doc, &options, &header, &source, &prototypes, &error)
      || !codegen_write (doc, &options, &error)) {
    fprintf (stderr, "gtkbgen: %s: %s\n", argv[1], error->message);
    status = 1;
  } else if (!opt_quiet) {
    printf ("Erzeugt: %s/%s.h und %s/%s.c (Typ %s)\n",
            options.out_dir, prefix, options.out_dir, prefix, type);
    if (prototypes->len > 0) {
      printf ("Zu implementierende Handler:\n");
      for (guint i = 0; i < prototypes->len; i++)
        printf ("  %s;\n", (char *) g_ptr_array_index (prototypes, i));
    }
  }

  uidoc_free (doc);
  return status;
}
