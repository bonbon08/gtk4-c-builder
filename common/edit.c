#include <stdlib.h>
#include "edit.h"
#include "catalog.h"

UiNode *
uiedit_root (const UiDoc *doc)
{
  for (guint i = 0; i < doc->objects->len; i++) {
    UiNode *node = g_ptr_array_index (doc->objects, i);

    if (g_str_equal (node->class_name, "GtkWindow"))
      return node;
  }
  return doc->objects->len > 0 ? g_ptr_array_index (doc->objects, 0) : NULL;
}

UiNode *
uiedit_container_for (const UiDoc *doc, UiNode *hit)
{
  const ClassInfo *info;
  UiNode *parent = NULL;

  if (hit == NULL)
    return NULL;

  info = catalog_class (hit->class_name);
  if (info != NULL && info->max_children == 1 && hit->children->len == 1) {
    UiNode *child = ((UiChild *) g_ptr_array_index (hit->children, 0))->node;

    if (catalog_is_container (child->class_name))
      return uiedit_container_for (doc, child);
  }

  if (info != NULL && info->container)
    return hit;

  uidoc_find_link (doc, hit, &parent);
  return parent;
}

static gboolean
target_accepts (UiNode *node, UiNode *target, const char **message)
{
  const ClassInfo *info = catalog_class (target->class_name);
  guint count = 0;

  if (info == NULL || !info->container) {
    *message = "Dieses Element kann keine Kinder aufnehmen";
    return FALSE;
  }

  if (node == target || uinode_is_ancestor (node, target)) {
    *message = "Ein Element kann nicht in sich selbst verschoben werden";
    return FALSE;
  }

  for (guint i = 0; i < target->children->len; i++) {
    UiChild *child = g_ptr_array_index (target->children, i);

    if (child->node != node)
      count++;
  }

  if (info->max_children > 0 && count >= info->max_children) {
    *message = "Dieser Container nimmt nur ein Kind auf";
    return FALSE;
  }

  return TRUE;
}

static int
layout_int (UiChild *child, const char *name)
{
  UiProp *prop = uiprop_find (child->props, name);

  return prop != NULL ? atoi (prop->value) : 0;
}

/* Erste freie Zelle in einem Raster mit zwei Spalten */
static void
set_free_grid_position (UiNode *grid, UiChild *link)
{
  for (guint position = 0;; position++) {
    int row = position / 2;
    int column = position % 2;
    gboolean taken = FALSE;

    for (guint i = 0; i < grid->children->len && !taken; i++) {
      UiChild *other = g_ptr_array_index (grid->children, i);

      taken = other != link && layout_int (other, "row") == row && layout_int (other, "column") == column;
    }

    if (!taken) {
      g_autofree char *row_text = g_strdup_printf ("%d", row);
      g_autofree char *column_text = g_strdup_printf ("%d", column);

      uiprop_set (link->props, "row", row_text);
      uiprop_set (link->props, "column", column_text);
      return;
    }
  }
}

gboolean
uiedit_place (UiDoc *doc, UiNode *node, UiNode *target, int index,
              gboolean attached, const char **message)
{
  const char *dummy = NULL;
  const ClassInfo *info;
  UiChild *link;

  if (message == NULL)
    message = &dummy;
  *message = NULL;

  if (target == NULL) {
    if (!g_str_equal (node->class_name, "GtkWindow")) {
      *message = "Zuerst ein Fenster hinzufügen";
      return FALSE;
    }
    if (uiedit_root (doc) != NULL && uiedit_root (doc) != node) {
      *message = "Es gibt schon ein Fenster – Elemente hineinlegen";
      return FALSE;
    }
    if (attached)
      uidoc_detach_node (doc, node);
    g_ptr_array_add (doc->objects, node);
    return TRUE;
  }

  if (g_str_equal (node->class_name, "GtkWindow")) {
    *message = "Ein Fenster kann nicht in ein anderes Element gelegt werden";
    return FALSE;
  }

  if (!target_accepts (node, target, message))
    return FALSE;

  /* Beim Verschieben im selben Container verschiebt sich der Index */
  if (attached) {
    int old_index = uinode_child_index (target, node);

    if (old_index >= 0 && index > old_index)
      index--;
    uidoc_detach_node (doc, node);
  }

  /*
   * Ein leeres Fenster oder ein leerer Rahmen bekommt zuerst eine Box, damit
   * danach beliebig viele Elemente hineinpassen. Ein Scrollbereich nicht: Er
   * braucht ein scrollbares Kind (z. B. Textbereich, Liste) direkt.
   */
  info = catalog_class (target->class_name);
  if (info != NULL && info->max_children == 1 && target->children->len == 0
      && !g_str_equal (target->class_name, "GtkScrolledWindow")
      && !catalog_is_container (node->class_name)) {
    UiNode *box = catalog_create_node (doc, "GtkBox");

    uinode_add_child (target, NULL, box);
    target = box;
    index = -1;
  }

  link = uinode_insert_child (target, index, NULL, node);

  /* Gitter: neue Kinder in ein Raster mit zwei Spalten setzen */
  if (g_str_equal (target->class_name, "GtkGrid"))
    set_free_grid_position (target, link);

  return TRUE;
}
