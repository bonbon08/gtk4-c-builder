/*
 * codegen – erzeugt aus einem UiDoc einen C-Header und eine C-Datei (GTK 4)
 *
 * Der Header enthält eine Struktur mit einem Zeiger pro Element mit ID,
 * PREFIX_new()/PREFIX_free() und die Prototypen aller Signal-Handler.
 * Die Handler bekommen die Struktur als letztes Argument.
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include <glib.h>
#include "uitree.h"

typedef struct {
  const char *prefix;      /* Dateiname und Funktionspräfix, z. B. "main_window" */
  const char *type_name;   /* Strukturname, z. B. "MainWindow" */
  const char *out_dir;     /* Zielverzeichnis, NULL = aktuelles */
  const char *source_name; /* nur für den Kommentar im Kopf, kann NULL sein */
} CodegenOptions;

/* Dateiname "main-window.ui" -> "main_window" */
char *codegen_default_prefix (const char *basename);
/* "main_window" -> "MainWindow" */
char *codegen_default_type   (const char *prefix);

/* Erzeugt Header und Quelltext im Speicher. prototypes (optional) bekommt die Handler-Prototypen (char*). */
gboolean codegen_generate (const UiDoc *doc, const CodegenOptions *options,
                           char **header, char **source, GPtrArray **prototypes,
                           GError **error);

/* Erzeugt und schreibt PREFIX.h und PREFIX.c in out_dir */
gboolean codegen_write (const UiDoc *doc, const CodegenOptions *options, GError **error);

#endif
