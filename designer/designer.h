/*
 * Gemeinsame Typen und Funktionen des Designers
 */

#ifndef DESIGNER_H
#define DESIGNER_H

#include <gtk/gtk.h>
#include "uitree.h"
#include "catalog.h"
#include "edit.h"

typedef struct {
  GtkApplication *app;
  GtkWindow *window;
  GtkLabel *status;
  GtkBox *props_box;          /* rechte Seite: Eigenschaften der Auswahl */

  GtkOverlay *canvas;         /* Mitte: Arbeitsfläche */
  GtkWidget *canvas_area;     /* GtkDrawingArea für Auswahl- und Zielrahmen */
  GtkBuilder *canvas_builder; /* lädt das aktuelle Modell als Vorschau */
  GHashTable *node_widgets;   /* UiNode* -> GtkWidget* */
  GHashTable *widget_nodes;   /* GtkWidget* -> UiNode* */

  UiDoc *doc;
  UiNode *selected;
  UiNode *hover;              /* Ziel-Container beim Ziehen */
  int hover_index;            /* Einfügeposition im Ziel, -1 = Ende */
  char *filename;
  gboolean dirty;             /* ungespeicherte Änderungen */
  GtkBuilder *preview;
} Designer;

/* ---------- Aktionen (actions.c) ---------- */

void designer_set_status (Designer *d, const char *text);
void designer_set_margins (GtkWidget *widget, int margin);
GtkWidget *designer_heading (const char *text);

gboolean designer_contains (Designer *d, UiNode *node);
void designer_add (Designer *d, const char *class_name, UiNode *hit, int index);
void designer_move (Designer *d, UiNode *node, UiNode *hit, int index);
void designer_remove_selected (Designer *d);
void designer_select (Designer *d, UiNode *node);
void designer_structure_changed (Designer *d);
void designer_property_changed (Designer *d);
void designer_mark_dirty (Designer *d, gboolean dirty);

/* ---------- Arbeitsfläche (canvas.c) ---------- */

GtkWidget *canvas_new (Designer *d);
void canvas_rebuild (Designer *d);
void canvas_clear (Designer *d);
void canvas_redraw (Designer *d);
UiNode *canvas_node_at (Designer *d, double x, double y);
/* Ziel-Container und Einfügeposition für einen Drop an (x, y) */
UiNode *canvas_drop_target (Designer *d, double x, double y, int *index);

/* ---------- Fenster (app.c) ---------- */

void build_ui (Designer *d, GtkApplication *app);
int designer_run (int argc, char **argv);

/* ---------- Eigenschaften-Panel (props.c) ---------- */

void props_update (Designer *d);

#endif
