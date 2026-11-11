/*
 * uitree – Datenmodell für GtkBuilder-.ui-Dateien (GTK 4)
 *
 * Wird von Generator, Designer und MCP-Server gemeinsam genutzt.
 * Elemente, die das Modell nicht versteht (z. B. <style>, <attributes>,
 * <menu>, eingebettete Objekte in Eigenschaften), werden als rohes XML
 * aufbewahrt und beim Schreiben unverändert wieder ausgegeben.
 */

#ifndef UITREE_H
#define UITREE_H

#include <glib.h>

typedef struct _UiProp UiProp;
typedef struct _UiSignal UiSignal;
typedef struct _UiChild UiChild;
typedef struct _UiNode UiNode;
typedef struct _UiDoc UiDoc;

struct _UiProp {
  char *name;
  char *value;
  gboolean translatable;
};

struct _UiSignal {
  char *name;          /* z. B. "clicked" oder "notify::active" */
  char *handler;
  char *object;        /* optionales object="…"-Attribut, kann NULL sein */
  gboolean swapped;
  gboolean after;
};

/* <child type="…"> – Verbindung zwischen Container und Kind-Objekt */
struct _UiChild {
  char *type;          /* kann NULL sein */
  GPtrArray *props;    /* UiProp* – Layout-Eigenschaften (<layout>), z. B. Gitter-Zeile */
  UiNode *node;
};

/* <object class="…" id="…"> */
struct _UiNode {
  char *class_name;
  char *id;            /* kann NULL sein */
  GPtrArray *props;    /* UiProp* */
  GPtrArray *signals;  /* UiSignal* */
  GPtrArray *children; /* UiChild* */
  GPtrArray *extras;   /* char* – unverstandene Elemente als rohes XML */
};

struct _UiDoc {
  GPtrArray *objects;  /* UiNode* – Top-Level-Objekte */
  GPtrArray *extras;   /* char* – andere Top-Level-Elemente (z. B. <menu>) */
};

UiProp   *uiprop_new          (const char *name, const char *value);
UiProp   *uiprop_find         (GPtrArray *props, const char *name);
void      uiprop_set          (GPtrArray *props, const char *name, const char *value);
void      uiprop_remove       (GPtrArray *props, const char *name);

UiSignal *uisignal_new        (const char *name, const char *handler);

UiNode   *uinode_new          (const char *class_name);
void      uinode_free         (UiNode *node);
UiChild  *uinode_add_child    (UiNode *parent, const char *type, UiNode *child);
UiChild  *uinode_insert_child (UiNode *parent, int index, const char *type, UiNode *child);
int       uinode_child_index  (const UiNode *parent, const UiNode *child);
gboolean  uinode_is_ancestor  (const UiNode *ancestor, const UiNode *node);

UiDoc    *uidoc_new           (void);
void      uidoc_free          (UiDoc *doc);
UiDoc    *uidoc_parse_file    (const char *path, GError **error);
UiDoc    *uidoc_parse_string  (const char *xml, gssize length, GError **error);
gboolean  uidoc_save          (const UiDoc *doc, const char *path, GError **error);

/* Mit with_signals = FALSE fehlen die <signal>-Elemente (für Vorschau und eingebetteten Code). */
char     *uidoc_to_string     (const UiDoc *doc, gboolean with_signals);
/* Nur ein Objekt als eigenständige Oberfläche */
char     *uinode_to_xml       (const UiNode *node, gboolean with_signals);

GPtrArray *uidoc_all_nodes    (const UiDoc *doc);
UiNode   *uidoc_find_id       (const UiDoc *doc, const char *id);
gboolean  uidoc_has_id        (const UiDoc *doc, const char *id);
char     *uidoc_unique_id     (const UiDoc *doc, const char *base);
void      uidoc_assign_ids    (UiDoc *doc);
UiChild  *uidoc_find_link     (const UiDoc *doc, const UiNode *node, UiNode **parent);
UiNode   *uidoc_detach_node   (UiDoc *doc, UiNode *node);
gboolean  uidoc_remove_node   (UiDoc *doc, UiNode *node);

/* Gültiger C-Bezeichner und kein Schlüsselwort */
gboolean  ui_is_c_identifier  (const char *name);

#endif
