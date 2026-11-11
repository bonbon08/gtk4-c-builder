/*
 * edit – Bearbeitungsregeln für das Modell (Einfügen, Verschieben)
 *
 * Gemeinsam für Designer und MCP-Server, damit beide sich gleich verhalten.
 */

#ifndef EDIT_H
#define EDIT_H

#include "uitree.h"

/* Das Fenster, das bearbeitet wird: das erste GtkWindow, sonst das erste Objekt */
UiNode *uiedit_root (const UiDoc *doc);

/*
 * In welchen Container gehört ein Element, das auf "hit" abgelegt wird?
 * Ein Fenster/Rahmen mit einer Box als einzigem Kind leitet an die Box weiter.
 */
UiNode *uiedit_container_for (const UiDoc *doc, UiNode *hit);

/*
 * Setzt "node" an Position "index" (-1 = ans Ende) in "target".
 * target == NULL bedeutet oberste Ebene (nur für Fenster erlaubt).
 * Mit attached = TRUE ist der Knoten schon im Modell und wird verschoben.
 * Ein leeres Fenster oder ein leerer Rahmen bekommt automatisch eine Box,
 * damit es mehr als ein Element aufnehmen kann.
 * Bei Fehlern wird FALSE zurückgegeben und *message beschreibt den Grund.
 */
gboolean uiedit_place (UiDoc *doc, UiNode *node, UiNode *target, int index,
                       gboolean attached, const char **message);

#endif
