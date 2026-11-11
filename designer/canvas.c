/*
 * Arbeitsfläche in der Mitte: zeigt das Modell live, nimmt Klicks und Drops an
 *
 * Das Modell wird mit GtkBuilder geladen (ohne Signale). Jede ID wird auf
 * das echte Widget abgebildet, damit Klicks und Drops zu Elementen werden.
 */

#include <stdio.h>
#include <stdlib.h>
#include "designer.h"

static GtkWidget *
placeholder_new (const char *text)
{
  GtkWidget *label = gtk_label_new (text);

  gtk_label_set_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_CENTER);
  gtk_widget_add_css_class (label, "dim-label");
  gtk_widget_set_halign (label, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (label, GTK_ALIGN_CENTER);
  gtk_widget_set_hexpand (label, TRUE);
  gtk_widget_set_vexpand (label, TRUE);
  designer_set_margins (label, 24);
  return label;
}

static void
destroy_builder (GtkBuilder *builder)
{
  GSList *objects = gtk_builder_get_objects (builder);

  for (GSList *l = objects; l != NULL; l = l->next) {
    if (GTK_IS_WINDOW (l->data))
      gtk_window_destroy (GTK_WINDOW (l->data));
  }
  g_slist_free (objects);
  g_object_unref (builder);
}

void
canvas_redraw (Designer *d)
{
  gtk_widget_queue_draw (d->canvas_area);
}

static gboolean
bounds_of (Designer *d, UiNode *node, graphene_rect_t *bounds)
{
  GtkWidget *widget = node != NULL ? g_hash_table_lookup (d->node_widgets, node) : NULL;

  return widget != NULL && gtk_widget_compute_bounds (widget, GTK_WIDGET (d->canvas), bounds);
}

static void
draw_outline (Designer *d, cairo_t *cr, UiNode *node,
              double red, double green, double blue, gboolean dashed)
{
  graphene_rect_t bounds;

  if (!bounds_of (d, node, &bounds))
    return;

  cairo_save (cr);
  cairo_set_source_rgb (cr, red, green, blue);
  cairo_set_line_width (cr, 2);
  if (dashed) {
    const double dash[] = { 6, 4 };
    cairo_set_dash (cr, dash, 2, 0);
  }
  cairo_rectangle (cr, bounds.origin.x + 1, bounds.origin.y + 1,
                   bounds.size.width - 2, bounds.size.height - 2);
  cairo_stroke (cr);
  cairo_restore (cr);
}

static gboolean
box_is_vertical (Designer *d, UiNode *box)
{
  GtkWidget *widget = g_hash_table_lookup (d->node_widgets, box);

  return widget == NULL || !GTK_IS_ORIENTABLE (widget)
         || gtk_orientable_get_orientation (GTK_ORIENTABLE (widget)) == GTK_ORIENTATION_VERTICAL;
}

/* Linie an der Stelle, an der ein abgelegtes Element in einer Box landet */
static void
draw_insert_marker (Designer *d, cairo_t *cr)
{
  graphene_rect_t box_bounds, child_bounds;
  gboolean vertical;
  double x0, y0, x1, y1;
  guint count;

  if (d->hover == NULL || !g_str_equal (d->hover->class_name, "GtkBox"))
    return;

  count = d->hover->children->len;
  if (count == 0 || !bounds_of (d, d->hover, &box_bounds))
    return;

  vertical = box_is_vertical (d, d->hover);
  if (d->hover_index >= 0 && (guint) d->hover_index < count) {
    UiChild *child = g_ptr_array_index (d->hover->children, d->hover_index);
    if (!bounds_of (d, child->node, &child_bounds))
      return;
    x0 = child_bounds.origin.x;
    y0 = child_bounds.origin.y;
  } else {
    UiChild *child = g_ptr_array_index (d->hover->children, count - 1);
    if (!bounds_of (d, child->node, &child_bounds))
      return;
    x0 = child_bounds.origin.x + child_bounds.size.width;
    y0 = child_bounds.origin.y + child_bounds.size.height;
  }

  if (vertical) {
    x0 = box_bounds.origin.x + 4;
    x1 = box_bounds.origin.x + box_bounds.size.width - 4;
    y1 = y0 = y0 - 1;
  } else {
    y0 = box_bounds.origin.y + 4;
    y1 = box_bounds.origin.y + box_bounds.size.height - 4;
    x1 = x0 = x0 - 1;
  }

  cairo_save (cr);
  cairo_set_source_rgb (cr, 0.20, 0.70, 0.30);
  cairo_set_line_width (cr, 3);
  cairo_move_to (cr, x0, y0);
  cairo_line_to (cr, x1, y1);
  cairo_stroke (cr);
  cairo_restore (cr);
}

static void
draw_func (GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data)
{
  Designer *d = data;

  draw_outline (d, cr, d->hover, 0.20, 0.70, 0.30, TRUE);
  draw_insert_marker (d, cr);
  draw_outline (d, cr, d->selected, 0.21, 0.52, 0.89, FALSE);
}

UiNode *
canvas_node_at (Designer *d, double x, double y)
{
  GtkWidget *widget = gtk_widget_pick (GTK_WIDGET (d->canvas), x, y, GTK_PICK_DEFAULT);

  while (widget != NULL) {
    UiNode *node = g_hash_table_lookup (d->widget_nodes, widget);

    if (node != NULL)
      return node;
    widget = gtk_widget_get_parent (widget);
  }
  return NULL;
}

UiNode *
canvas_drop_target (Designer *d, double x, double y, int *index)
{
  UiNode *hit = canvas_node_at (d, x, y);
  UiNode *target = uiedit_container_for (d->doc, hit ? hit : uiedit_root (d->doc));
  gboolean vertical;

  *index = -1;
  if (target == NULL || !g_str_equal (target->class_name, "GtkBox"))
    return target;

  /* In einer Box: vor dem ersten Kind, dessen Mitte hinter dem Zeiger liegt */
  vertical = box_is_vertical (d, target);
  for (guint i = 0; i < target->children->len; i++) {
    UiChild *child = g_ptr_array_index (target->children, i);
    graphene_rect_t bounds;

    if (!bounds_of (d, child->node, &bounds))
      continue;
    if (vertical ? y < bounds.origin.y + bounds.size.height / 2
                 : x < bounds.origin.x + bounds.size.width / 2) {
      *index = (int) i;
      break;
    }
  }
  return target;
}

/* ---------- Klick und Ziehen ---------- */

static void
on_pressed (GtkGestureClick *gesture, int n_press, double x, double y, gpointer data)
{
  Designer *d = data;

  /* Ein Klick wählt aus und darf nicht den Knopf darunter auslösen */
  gtk_gesture_set_state (GTK_GESTURE (gesture), GTK_EVENT_SEQUENCE_CLAIMED);
  designer_select (d, canvas_node_at (d, x, y));
}

static GdkContentProvider *
on_drag_prepare (GtkDragSource *source, double x, double y, gpointer data)
{
  Designer *d = data;
  UiNode *node = canvas_node_at (d, x, y);
  g_autofree char *text = NULL;

  if (node == NULL || node == uiedit_root (d->doc))
    return NULL;

  text = g_strdup_printf ("move:%p", (void *) node);
  return gdk_content_provider_new_typed (G_TYPE_STRING, text);
}

/* ---------- Ablegen ---------- */

static GdkDragAction
on_motion (GtkDropTarget *target, double x, double y, gpointer data)
{
  Designer *d = data;
  int index;
  UiNode *over = canvas_drop_target (d, x, y, &index);

  if (over != d->hover || index != d->hover_index) {
    d->hover = over;
    d->hover_index = index;
    canvas_redraw (d);
  }
  return GDK_ACTION_COPY;
}

static void
on_leave (GtkDropTarget *target, gpointer data)
{
  Designer *d = data;

  d->hover = NULL;
  canvas_redraw (d);
}

static gboolean
on_drop (GtkDropTarget *target, const GValue *value, double x, double y, gpointer data)
{
  Designer *d = data;
  const char *text = g_value_get_string (value);
  int index;
  UiNode *container = canvas_drop_target (d, x, y, &index);

  d->hover = NULL;
  canvas_redraw (d);
  if (text == NULL)
    return FALSE;

  if (g_str_has_prefix (text, "move:")) {
    UiNode *node = NULL;

    if (sscanf (text + 5, "%p", (void **) &node) != 1 || !designer_contains (d, node))
      return FALSE;
    designer_move (d, node, container, index);
  } else if (catalog_class (text) != NULL) {
    designer_add (d, text, container, index);
  } else {
    return FALSE;
  }
  return TRUE;
}

/* ---------- Aufbau ---------- */

GtkWidget *
canvas_new (Designer *d)
{
  GtkWidget *overlay = gtk_overlay_new ();
  GtkWidget *area = gtk_drawing_area_new ();
  GtkGesture *click = gtk_gesture_click_new ();
  GtkDragSource *drag = gtk_drag_source_new ();
  GtkDropTarget *drop = gtk_drop_target_new (G_TYPE_STRING, GDK_ACTION_COPY | GDK_ACTION_MOVE);

  d->canvas = GTK_OVERLAY (overlay);
  d->canvas_area = area;
  d->hover_index = -1;
  d->node_widgets = g_hash_table_new (g_direct_hash, g_direct_equal);
  d->widget_nodes = g_hash_table_new (g_direct_hash, g_direct_equal);

  gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (area), draw_func, d, NULL);
  gtk_widget_set_can_target (area, FALSE);
  gtk_overlay_add_overlay (d->canvas, area);

  gtk_event_controller_set_propagation_phase (GTK_EVENT_CONTROLLER (click), GTK_PHASE_CAPTURE);
  g_signal_connect (click, "pressed", G_CALLBACK (on_pressed), d);
  gtk_widget_add_controller (overlay, GTK_EVENT_CONTROLLER (click));

  gtk_drag_source_set_actions (drag, GDK_ACTION_MOVE);
  g_signal_connect (drag, "prepare", G_CALLBACK (on_drag_prepare), d);
  gtk_widget_add_controller (overlay, GTK_EVENT_CONTROLLER (drag));

  g_signal_connect (drop, "motion", G_CALLBACK (on_motion), d);
  g_signal_connect (drop, "leave", G_CALLBACK (on_leave), d);
  g_signal_connect (drop, "drop", G_CALLBACK (on_drop), d);
  gtk_widget_add_controller (overlay, GTK_EVENT_CONTROLLER (drop));

  gtk_overlay_set_child (d->canvas, placeholder_new ("Ziehe ein Fenster aus der Palette hierher"));
  return overlay;
}

void
canvas_clear (Designer *d)
{
  if (d->canvas_builder != NULL) {
    destroy_builder (d->canvas_builder);
    d->canvas_builder = NULL;
  }
  g_clear_pointer (&d->node_widgets, g_hash_table_unref);
  g_clear_pointer (&d->widget_nodes, g_hash_table_unref);
}

static void
set_canvas_size (Designer *d, UiNode *root)
{
  UiProp *width = root != NULL ? uiprop_find (root->props, "default-width") : NULL;
  UiProp *height = root != NULL ? uiprop_find (root->props, "default-height") : NULL;
  int w = width != NULL ? atoi (width->value) : 400;
  int h = height != NULL ? atoi (height->value) : 300;

  gtk_widget_set_size_request (GTK_WIDGET (d->canvas), MAX (w, 50), MAX (h, 50));
}

void
canvas_rebuild (Designer *d)
{
  UiNode *root = uiedit_root (d->doc);
  UiNode *content_node = NULL;
  GtkWidget *content = NULL;
  GError *error = NULL;
  g_autofree char *xml = NULL;
  g_autoptr (GPtrArray) nodes = NULL;

  d->hover = NULL;
  g_hash_table_remove_all (d->node_widgets);
  g_hash_table_remove_all (d->widget_nodes);

  /* Alten Inhalt zuerst lösen, dann den alten Builder freigeben */
  gtk_overlay_set_child (d->canvas, placeholder_new ("Ziehe ein Fenster aus der Palette hierher"));
  if (d->canvas_builder != NULL) {
    destroy_builder (d->canvas_builder);
    d->canvas_builder = NULL;
  }

  set_canvas_size (d, root);
  if (root == NULL) {
    canvas_redraw (d);
    return;
  }

  /*
   * Ist das Wurzelelement ein Fenster, wird nur sein Inhalt gebaut. Das Fenster
   * selbst ist die Arbeitsfläche und wird nie als echtes Fenster erzeugt.
   */
  if (g_str_equal (root->class_name, "GtkWindow")) {
    if (root->children->len > 0) {
      content_node = ((UiChild *) g_ptr_array_index (root->children, 0))->node;
      xml = uinode_to_xml (content_node, FALSE);
    } else {
      gtk_overlay_set_child (d->canvas, placeholder_new ("Leeres Fenster – Elemente hierher ziehen"));
    }
  } else {
    content_node = root;
    xml = uinode_to_xml (root, FALSE);
  }

  /* Das Fenster selbst: Klick ins Leere wählt es aus */
  g_hash_table_insert (d->node_widgets, root, d->canvas);
  g_hash_table_insert (d->widget_nodes, d->canvas, root);

  if (content_node == NULL) {
    canvas_redraw (d);
    return;
  }

  d->canvas_builder = gtk_builder_new ();
  if (!gtk_builder_add_from_string (d->canvas_builder, xml, -1, &error)) {
    g_autofree char *text = g_strdup_printf ("Vorschau-Fehler: %s", error->message);

    gtk_overlay_set_child (d->canvas, placeholder_new (text));
    g_clear_error (&error);
    canvas_redraw (d);
    return;
  }

  content = GTK_WIDGET (gtk_builder_get_object (d->canvas_builder, content_node->id));
  if (content == NULL) {
    canvas_redraw (d);
    return;
  }

  gtk_widget_set_hexpand (content, TRUE);
  gtk_widget_set_vexpand (content, TRUE);
  gtk_widget_set_halign (content, GTK_ALIGN_FILL);
  gtk_widget_set_valign (content, GTK_ALIGN_FILL);
  gtk_overlay_set_child (d->canvas, content);

  nodes = uidoc_all_nodes (d->doc);
  for (guint i = 0; i < nodes->len; i++) {
    UiNode *node = g_ptr_array_index (nodes, i);
    GObject *object;

    if (node == root || node->id == NULL || node->id[0] == '\0')
      continue;

    object = gtk_builder_get_object (d->canvas_builder, node->id);
    if (!GTK_IS_WIDGET (object) || g_hash_table_contains (d->widget_nodes, object))
      continue;

    g_hash_table_insert (d->node_widgets, node, object);
    g_hash_table_insert (d->widget_nodes, object, node);

    /* Leere Container hätten keine Größe und wären nicht zu treffen */
    if (catalog_is_container (node->class_name) && node->children->len == 0)
      gtk_widget_add_css_class (GTK_WIDGET (object), "design-empty");
  }

  canvas_redraw (d);
}
