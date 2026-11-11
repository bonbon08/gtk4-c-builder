#include "catalog.h"

#define SPECS(array) array, G_N_ELEMENTS (array)

static const ClassInfo CLASSES[] = {
  { "GtkWindow",         "Fenster",          TRUE,  1 },
  { "GtkBox",            "Box",              TRUE,  0 },
  { "GtkGrid",           "Gitter",           TRUE,  0 },
  { "GtkFrame",          "Rahmen",           TRUE,  1 },
  { "GtkScrolledWindow", "Scrollbereich",    TRUE,  1 },
  { "GtkButton",         "Knopf",            FALSE, 0 },
  { "GtkToggleButton",   "Umschaltknopf",    FALSE, 0 },
  { "GtkLabel",          "Beschriftung",     FALSE, 0 },
  { "GtkEntry",          "Eingabefeld",      FALSE, 0 },
  { "GtkTextView",       "Textbereich",      FALSE, 0 },
  { "GtkCheckButton",    "Kontrollkästchen", FALSE, 0 },
  { "GtkSwitch",         "Schalter",         FALSE, 0 },
  { "GtkProgressBar",    "Fortschritt",      FALSE, 0 },
  { "GtkSpinner",        "Ladeanzeige",      FALSE, 0 },
  { "GtkImage",          "Bild",             FALSE, 0 },
  { "GtkSeparator",      "Trennlinie",       FALSE, 0 },
  { NULL, NULL, FALSE, 0 }
};

static const char *const ORIENTATION_CHOICES[] = { "horizontal", "vertical", NULL };
static const char *const ALIGN_CHOICES[] = { "fill", "start", "end", "center", "baseline", NULL };
static const char *const JUSTIFY_CHOICES[] = { "left", "center", "right", "fill", NULL };
static const char *const POLICY_CHOICES[] = { "automatic", "always", "never", "external", NULL };
static const char *const WRAP_CHOICES[] = { "none", "char", "word", "word-char", NULL };

/* Gilt für alle Widgets */
static const PropSpec COMMON_SPECS[] = {
  { "visible",        "Sichtbar",              PROP_BOOL,   "true",  0,  0,    NULL },
  { "sensitive",      "Bedienbar",             PROP_BOOL,   "true",  0,  0,    NULL },
  { "tooltip-text",   "Tooltip",               PROP_STRING, "",      0,  0,    NULL },
  { "halign",         "Horizontal ausrichten", PROP_ENUM,   "fill",  0,  0,    ALIGN_CHOICES },
  { "valign",         "Vertikal ausrichten",   PROP_ENUM,   "fill",  0,  0,    ALIGN_CHOICES },
  { "hexpand",        "Horizontal ausdehnen",  PROP_BOOL,   "false", 0,  0,    NULL },
  { "vexpand",        "Vertikal ausdehnen",    PROP_BOOL,   "false", 0,  0,    NULL },
  { "margin-start",   "Rand links",            PROP_INT,    "0",     0,  500,  NULL },
  { "margin-end",     "Rand rechts",           PROP_INT,    "0",     0,  500,  NULL },
  { "margin-top",     "Rand oben",             PROP_INT,    "0",     0,  500,  NULL },
  { "margin-bottom",  "Rand unten",            PROP_INT,    "0",     0,  500,  NULL },
  { "width-request",  "Mindestbreite",         PROP_INT,    "-1",   -1,  4000, NULL },
  { "height-request", "Mindesthöhe",           PROP_INT,    "-1",   -1,  4000, NULL },
};

static const PropSpec WINDOW_SPECS[] = {
  { "title",          "Titel",          PROP_STRING, "Fenster", 0, 0,    NULL },
  { "default-width",  "Breite",         PROP_INT,    "400",     1, 4000, NULL },
  { "default-height", "Höhe",           PROP_INT,    "300",     1, 4000, NULL },
  { "resizable",      "Größe änderbar", PROP_BOOL,   "true",    0, 0,    NULL },
};

static const PropSpec BOX_SPECS[] = {
  { "orientation", "Ausrichtung", PROP_ENUM, "vertical", 0, 0,   ORIENTATION_CHOICES },
  { "spacing",     "Abstand",     PROP_INT,  "6",        0, 200, NULL },
  { "homogeneous", "Gleich groß", PROP_BOOL, "false",    0, 0,   NULL },
};

static const PropSpec GRID_SPECS[] = {
  { "row-spacing",        "Zeilenabstand",       PROP_INT,  "6",     0, 200, NULL },
  { "column-spacing",     "Spaltenabstand",      PROP_INT,  "6",     0, 200, NULL },
  { "row-homogeneous",    "Zeilen gleich groß",  PROP_BOOL, "false", 0, 0,   NULL },
  { "column-homogeneous", "Spalten gleich groß", PROP_BOOL, "false", 0, 0,   NULL },
};

static const PropSpec FRAME_SPECS[] = {
  { "label", "Beschriftung", PROP_STRING, "", 0, 0, NULL },
};

static const PropSpec SCROLLED_SPECS[] = {
  { "hscrollbar-policy",  "Horizontaler Balken", PROP_ENUM, "automatic", 0, 0,    POLICY_CHOICES },
  { "vscrollbar-policy",  "Vertikaler Balken",   PROP_ENUM, "automatic", 0, 0,    POLICY_CHOICES },
  { "has-frame",          "Rahmen zeigen",       PROP_BOOL, "false",     0, 0,    NULL },
  { "min-content-height", "Mindesthöhe Inhalt",  PROP_INT,  "-1",       -1, 4000, NULL },
};

static const PropSpec BUTTON_SPECS[] = {
  { "label",     "Text",          PROP_STRING, "Knopf", 0, 0, NULL },
  { "icon-name", "Symbol",        PROP_STRING, "",      0, 0, NULL },
  { "has-frame", "Rahmen zeigen", PROP_BOOL,   "true",  0, 0, NULL },
};

static const PropSpec TOGGLE_SPECS[] = {
  { "label",  "Text",      PROP_STRING, "Umschaltknopf", 0, 0, NULL },
  { "active", "Gedrückt",  PROP_BOOL,   "false",         0, 0, NULL },
};

static const PropSpec LABEL_SPECS[] = {
  { "label",      "Text",             PROP_STRING, "Text",  0, 0, NULL },
  { "wrap",       "Umbrechen",        PROP_BOOL,   "false", 0, 0, NULL },
  { "selectable", "Auswählbar",       PROP_BOOL,   "false", 0, 0, NULL },
  { "use-markup", "Pango-Markup",     PROP_BOOL,   "false", 0, 0, NULL },
  { "justify",    "Textausrichtung",  PROP_ENUM,   "left",  0, 0, JUSTIFY_CHOICES },
  { "xalign",     "Horizontal (0–1)", PROP_DOUBLE, "0.5",   0, 1, NULL },
};

static const PropSpec ENTRY_SPECS[] = {
  { "text",             "Inhalt",           PROP_STRING, "",     0, 0,     NULL },
  { "placeholder-text", "Platzhalter",      PROP_STRING, "",     0, 0,     NULL },
  { "max-length",       "Max. Länge (0=∞)", PROP_INT,    "0",    0, 10000, NULL },
  { "editable",         "Bearbeitbar",      PROP_BOOL,   "true", 0, 0,     NULL },
  { "visibility",       "Text sichtbar",    PROP_BOOL,   "true", 0, 0,     NULL },
};

static const PropSpec TEXTVIEW_SPECS[] = {
  { "editable",  "Bearbeitbar",    PROP_BOOL, "true",      0, 0, NULL },
  { "monospace", "Festbreite",     PROP_BOOL, "false",     0, 0, NULL },
  { "wrap-mode", "Zeilenumbruch",  PROP_ENUM, "word",      0, 0, WRAP_CHOICES },
};

static const PropSpec CHECK_SPECS[] = {
  { "label",  "Text",       PROP_STRING, "Option", 0, 0, NULL },
  { "active", "Angekreuzt", PROP_BOOL,   "false",  0, 0, NULL },
};

static const PropSpec SWITCH_SPECS[] = {
  { "active", "Eingeschaltet", PROP_BOOL, "false", 0, 0, NULL },
};

static const PropSpec PROGRESS_SPECS[] = {
  { "fraction",  "Anteil (0–1)",   PROP_DOUBLE, "0",     0, 1, NULL },
  { "show-text", "Text anzeigen",  PROP_BOOL,   "false", 0, 0, NULL },
  { "text",      "Text",           PROP_STRING, "",      0, 0, NULL },
};

static const PropSpec SPINNER_SPECS[] = {
  { "spinning", "Dreht sich", PROP_BOOL, "true", 0, 0, NULL },
};

static const PropSpec IMAGE_SPECS[] = {
  { "icon-name", "Symbol",       PROP_STRING, "image-x-generic", 0, 0,   NULL },
  { "pixel-size", "Größe (px)",  PROP_INT,    "-1",             -1, 512, NULL },
};

static const PropSpec SEPARATOR_SPECS[] = {
  { "orientation", "Ausrichtung", PROP_ENUM, "horizontal", 0, 0, ORIENTATION_CHOICES },
};

/* Gilt nur für Kinder eines Gitters (steht in <layout>) */
static const PropSpec GRID_CHILD_SPECS[] = {
  { "row",         "Zeile",           PROP_INT, "0", 0, 100, NULL },
  { "column",      "Spalte",          PROP_INT, "0", 0, 100, NULL },
  { "row-span",    "Zeilen belegen",  PROP_INT, "1", 1, 100, NULL },
  { "column-span", "Spalten belegen", PROP_INT, "1", 1, 100, NULL },
};

static const struct {
  const char *class_name;
  const PropSpec *specs;
  gsize count;
} CLASS_SPECS[] = {
  { "GtkWindow",         SPECS (WINDOW_SPECS) },
  { "GtkBox",            SPECS (BOX_SPECS) },
  { "GtkGrid",           SPECS (GRID_SPECS) },
  { "GtkFrame",          SPECS (FRAME_SPECS) },
  { "GtkScrolledWindow", SPECS (SCROLLED_SPECS) },
  { "GtkButton",         SPECS (BUTTON_SPECS) },
  { "GtkToggleButton",   SPECS (TOGGLE_SPECS) },
  { "GtkLabel",          SPECS (LABEL_SPECS) },
  { "GtkEntry",          SPECS (ENTRY_SPECS) },
  { "GtkTextView",       SPECS (TEXTVIEW_SPECS) },
  { "GtkCheckButton",    SPECS (CHECK_SPECS) },
  { "GtkSwitch",         SPECS (SWITCH_SPECS) },
  { "GtkProgressBar",    SPECS (PROGRESS_SPECS) },
  { "GtkSpinner",        SPECS (SPINNER_SPECS) },
  { "GtkImage",          SPECS (IMAGE_SPECS) },
  { "GtkSeparator",      SPECS (SEPARATOR_SPECS) },
};

/* Startwerte für neu eingefügte Elemente */
static const struct {
  const char *class_name;
  const char *name;
  const char *value;
} INITIAL_PROPS[] = {
  { "GtkWindow",         "title",              "Fenster" },
  { "GtkWindow",         "default-width",      "400" },
  { "GtkWindow",         "default-height",     "300" },
  { "GtkBox",            "orientation",        "vertical" },
  { "GtkBox",            "spacing",            "6" },
  { "GtkGrid",           "row-spacing",        "6" },
  { "GtkGrid",           "column-spacing",     "6" },
  { "GtkFrame",          "label",              "Rahmen" },
  { "GtkScrolledWindow", "min-content-height", "80" },
  { "GtkButton",         "label",              "Knopf" },
  { "GtkToggleButton",   "label",              "Umschaltknopf" },
  { "GtkLabel",          "label",              "Text" },
  { "GtkEntry",          "placeholder-text",   "Eingabe" },
  { "GtkTextView",       "wrap-mode",          "word" },
  { "GtkCheckButton",    "label",              "Option" },
  { "GtkProgressBar",    "fraction",           "0.5" },
  { "GtkSpinner",        "spinning",           "true" },
  { "GtkImage",          "icon-name",          "image-x-generic" },
};

const ClassInfo *
catalog_classes (void)
{
  return CLASSES;
}

const ClassInfo *
catalog_class (const char *class_name)
{
  for (const ClassInfo *info = CLASSES; info->class_name != NULL; info++) {
    if (g_str_equal (info->class_name, class_name))
      return info;
  }
  return NULL;
}

gboolean
catalog_is_container (const char *class_name)
{
  const ClassInfo *info = catalog_class (class_name);

  return info != NULL && info->container;
}

GPtrArray *
catalog_prop_specs (const char *class_name)
{
  GPtrArray *out = g_ptr_array_new ();

  for (gsize i = 0; i < G_N_ELEMENTS (CLASS_SPECS); i++) {
    if (!g_str_equal (CLASS_SPECS[i].class_name, class_name))
      continue;
    for (gsize j = 0; j < CLASS_SPECS[i].count; j++)
      g_ptr_array_add (out, (gpointer) &CLASS_SPECS[i].specs[j]);
  }

  /* Allgemeine Widget-Eigenschaften nach den klassenspezifischen */
  for (gsize i = 0; i < G_N_ELEMENTS (COMMON_SPECS); i++)
    g_ptr_array_add (out, (gpointer) &COMMON_SPECS[i]);

  return out;
}

GPtrArray *
catalog_child_specs (const char *parent_class)
{
  GPtrArray *out = g_ptr_array_new ();

  if (g_str_equal (parent_class, "GtkGrid")) {
    for (gsize i = 0; i < G_N_ELEMENTS (GRID_CHILD_SPECS); i++)
      g_ptr_array_add (out, (gpointer) &GRID_CHILD_SPECS[i]);
  }
  return out;
}

const char *
catalog_prop_type_name (PropType type)
{
  switch (type) {
    case PROP_STRING: return "string";
    case PROP_BOOL:   return "bool";
    case PROP_INT:    return "int";
    case PROP_DOUBLE: return "double";
    case PROP_ENUM:   return "enum";
  }
  return "string";
}

UiNode *
catalog_create_node (const UiDoc *doc, const char *class_name)
{
  UiNode *node = uinode_new (class_name);
  g_autofree char *base = g_ascii_strdown (g_str_has_prefix (class_name, "Gtk")
                                             ? class_name + 3
                                             : class_name, -1);

  node->id = uidoc_unique_id (doc, base);
  for (gsize i = 0; i < G_N_ELEMENTS (INITIAL_PROPS); i++) {
    if (g_str_equal (INITIAL_PROPS[i].class_name, class_name))
      uiprop_set (node->props, INITIAL_PROPS[i].name, INITIAL_PROPS[i].value);
  }
  return node;
}
