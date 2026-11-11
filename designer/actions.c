/*
 * Änderungen am Modell: Elemente einfügen, verschieben, entfernen, auswählen
 *
 * Die Regeln selbst stehen in common/edit.c, damit MCP-Server und
 * Designer sich gleich verhalten.
 */

#include "designer.h"

void
designer_set_status (Designer *d, const char *text)
{
  gtk_label_set_text (d->status, text);
}

void
designer_set_margins (GtkWidget *widget, int margin)
{
  gtk_widget_set_margin_start (widget, margin);
  gtk_widget_set_margin_end (widget, margin);
  gtk_widget_set_margin_top (widget, margin);
  gtk_widget_set_margin_bottom (widget, margin);
}

GtkWidget *
designer_heading (const char *text)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_xalign (GTK_LABEL (label), 0);
  gtk_widget_add_css_class (label, "heading");
  return label;
}

void
designer_mark_dirty (Designer *d, gboolean dirty)
{
  g_autofree char *base = d->filename ? g_path_get_basename (d->filename) : NULL;
  g_autofree char *title = NULL;

  d->dirty = dirty;
  title = g_strdup_printf ("%sGTK-Builder – %s", dirty ? "• " : "", base ? base : "Neu");
  gtk_window_set_title (d->window, title);
}

gboolean
designer_contains (Designer *d, UiNode *node)
{
  g_autoptr (GPtrArray) nodes = uidoc_all_nodes (d->doc);

  return g_ptr_array_find (nodes, node, NULL);
}

void
designer_add (Designer *d, const char *class_name, UiNode *hit, int index)
{
  UiNode *node = catalog_create_node (d->doc, class_name);
  UiNode *target = NULL;
  const char *message = NULL;

  /* Ein neues Fenster kommt immer nach oben, nie in ein anderes Element */
  if (!g_str_equal (class_name, "GtkWindow"))
    target = uiedit_container_for (d->doc, hit ? hit : uiedit_root (d->doc));

  if (!uiedit_place (d->doc, node, target, index, FALSE, &message)) {
    designer_set_status (d, message);
    uinode_free (node);
    return;
  }

  designer_select (d, node);
  designer_structure_changed (d);
  designer_set_status (d, "Element eingefügt");
}

void
designer_move (Designer *d, UiNode *node, UiNode *hit, int index)
{
  UiNode *target = uiedit_container_for (d->doc, hit ? hit : uiedit_root (d->doc));
  const char *message = NULL;

  if (!uiedit_place (d->doc, node, target, index, TRUE, &message)) {
    designer_set_status (d, message);
    return;
  }

  designer_select (d, node);
  designer_structure_changed (d);
  designer_set_status (d, "Element verschoben");
}

void
designer_remove_selected (Designer *d)
{
  if (d->selected == NULL)
    return;

  uidoc_remove_node (d->doc, d->selected);
  d->selected = NULL;
  designer_structure_changed (d);
  designer_set_status (d, "Element entfernt");
}

void
designer_select (Designer *d, UiNode *node)
{
  d->selected = node;
  props_update (d);
  canvas_redraw (d);
}

void
designer_structure_changed (Designer *d)
{
  canvas_rebuild (d);
  props_update (d);
  designer_mark_dirty (d, TRUE);
}

void
designer_property_changed (Designer *d)
{
  canvas_rebuild (d);
  designer_mark_dirty (d, TRUE);
}
