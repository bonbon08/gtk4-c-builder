/*
 * catalog – welche Elemente es gibt und welche Standard-Eigenschaften sie haben
 */

#ifndef CATALOG_H
#define CATALOG_H

#include <glib.h>
#include "uitree.h"

typedef struct {
  const char *class_name;     /* z. B. "GtkButton" */
  const char *label;          /* Anzeigename im Designer */
  gboolean container;
  guint max_children;         /* 0 = unbegrenzt */
} ClassInfo;

typedef enum {
  PROP_STRING,
  PROP_BOOL,
  PROP_INT,
  PROP_DOUBLE,
  PROP_ENUM
} PropType;

typedef struct {
  const char *name;           /* GTK-Property-Name, z. B. "label" */
  const char *label;          /* Anzeige im Designer */
  PropType type;
  const char *def;            /* Standardwert als Text */
  double min;
  double max;
  const char *const *choices; /* nur PROP_ENUM, NULL-terminiert */
} PropSpec;

/* Alle Elemente der Palette, das letzte hat class_name == NULL */
const ClassInfo *catalog_classes      (void);
const ClassInfo *catalog_class        (const char *class_name);
gboolean         catalog_is_container (const char *class_name);

/* const PropSpec*, freigeben mit g_ptr_array_unref */
GPtrArray *catalog_prop_specs  (const char *class_name);
/* Layout-Eigenschaften für Kinder dieses Containers (z. B. Gitter-Position) */
GPtrArray *catalog_child_specs (const char *parent_class);
const char *catalog_prop_type_name (PropType type);

/* Neues Element mit eindeutiger ID und sinnvollen Startwerten */
UiNode *catalog_create_node (const UiDoc *doc, const char *class_name);

#endif
