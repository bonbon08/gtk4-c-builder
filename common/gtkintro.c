#include "gtkintro.h"

#include <gtk/gtk.h>

#define GTKINTRO_ERROR (g_quark_from_static_string ("gtkintro-error"))

void
gtkintro_init (void)
{
  static gsize initialized = 0;

  if (g_once_init_enter (&initialized)) {
    gtk_test_register_all_types ();
    g_once_init_leave (&initialized, 1);
  }
}

static GType
lookup_class (const char *class_name)
{
  GType type;

  gtkintro_init ();
  type = g_type_from_name (class_name);
  if (type == 0 || !G_TYPE_IS_OBJECT (type))
    return 0;

  /* Signale werden erst im class_init angelegt */
  g_type_class_unref (g_type_class_ref (type));
  return type;
}

gboolean
gtkintro_class_exists (const char *class_name)
{
  return lookup_class (class_name) != 0;
}

gboolean
gtkintro_property_type (const char *class_name, const char *property, char **type_name)
{
  GType type = lookup_class (class_name);
  GObjectClass *klass;
  GParamSpec *pspec;

  if (type == 0)
    return FALSE;

  klass = g_type_class_ref (type);
  pspec = g_object_class_find_property (klass, property);
  if (pspec != NULL && type_name != NULL)
    *type_name = g_strdup (g_type_name (pspec->value_type));
  g_type_class_unref (klass);
  return pspec != NULL;
}

static void
add_signals_of (GType type, GHashTable *names)
{
  guint n_ids = 0;
  guint *ids = g_signal_list_ids (type, &n_ids);

  for (guint i = 0; i < n_ids; i++)
    g_hash_table_add (names, (gpointer) g_signal_name (ids[i]));
  g_free (ids);
}

static int
compare_strings (gconstpointer a, gconstpointer b)
{
  return g_strcmp0 (*(const char **) a, *(const char **) b);
}

GPtrArray *
gtkintro_list_signals (const char *class_name)
{
  GPtrArray *out = g_ptr_array_new_with_free_func (g_free);
  g_autoptr (GHashTable) names = g_hash_table_new (g_str_hash, g_str_equal);
  GType type = lookup_class (class_name);
  GHashTableIter iter;
  gpointer key;

  for (GType t = type; t != 0; t = g_type_parent (t)) {
    guint n_ifaces = 0;
    GType *ifaces;

    add_signals_of (t, names);

    ifaces = g_type_interfaces (t, &n_ifaces);
    for (guint i = 0; i < n_ifaces; i++) {
      gpointer iface = g_type_default_interface_ref (ifaces[i]);

      add_signals_of (ifaces[i], names);
      g_type_default_interface_unref (iface);
    }
    g_free (ifaces);
  }

  g_hash_table_iter_init (&iter, names);
  while (g_hash_table_iter_next (&iter, &key, NULL))
    g_ptr_array_add (out, g_strdup (key));
  g_ptr_array_sort (out, compare_strings);
  return out;
}

/* C-Typ für einen GType, wie er in einem Prototyp steht */
static char *
c_type (GType type)
{
  type &= ~G_SIGNAL_TYPE_STATIC_SCOPE;

  switch (G_TYPE_FUNDAMENTAL (type)) {
    case G_TYPE_NONE:    return g_strdup ("void");
    case G_TYPE_CHAR:    return g_strdup ("gchar");
    case G_TYPE_UCHAR:   return g_strdup ("guchar");
    case G_TYPE_BOOLEAN: return g_strdup ("gboolean");
    case G_TYPE_INT:     return g_strdup ("int");
    case G_TYPE_UINT:    return g_strdup ("guint");
    case G_TYPE_LONG:    return g_strdup ("glong");
    case G_TYPE_ULONG:   return g_strdup ("gulong");
    case G_TYPE_INT64:   return g_strdup ("gint64");
    case G_TYPE_UINT64:  return g_strdup ("guint64");
    case G_TYPE_FLOAT:   return g_strdup ("float");
    case G_TYPE_DOUBLE:  return g_strdup ("double");
    case G_TYPE_STRING:  return g_strdup ("const char *");
    case G_TYPE_POINTER: return g_strdup ("gpointer");
    case G_TYPE_VARIANT: return g_strdup ("GVariant *");
    case G_TYPE_PARAM:   return g_strdup ("GParamSpec *");
    case G_TYPE_ENUM:
    case G_TYPE_FLAGS:   return g_strdup (g_type_name (type));
    default:
      break;
  }

  if (G_TYPE_IS_BOXED (type) || G_TYPE_IS_INSTANTIATABLE (type) || G_TYPE_IS_INTERFACE (type))
    return g_strdup_printf ("%s *", g_type_name (type));
  return g_strdup ("gpointer");
}

static void
append_param (GString *s, const char *type, const char *name)
{
  if (s->str[s->len - 1] != '(')
    g_string_append (s, ", ");
  g_string_append (s, type);
  if (!g_str_has_suffix (type, "*"))
    g_string_append_c (s, ' ');
  g_string_append (s, name);
}

static gboolean
query_signal (const char *class_name, const char *signal, GSignalQuery *query, GError **error)
{
  GType type = lookup_class (class_name);
  guint id;
  GQuark detail;

  if (type == 0) {
    g_set_error (error, GTKINTRO_ERROR, 0, "Unbekannte Klasse '%s'", class_name);
    return FALSE;
  }
  if (!g_signal_parse_name (signal, type, &id, &detail, TRUE)) {
    g_set_error (error, GTKINTRO_ERROR, 0, "%s hat kein Signal '%s'", class_name, signal);
    return FALSE;
  }

  g_signal_query (id, query);
  return TRUE;
}

/* Parameterliste "(self, arg1, …, user)" – bei swapped sind erstes und letztes vertauscht */
static char *
build_params (const char *class_name, const GSignalQuery *query, gboolean swapped,
              const char *user_type, const char *user_name)
{
  GString *s = g_string_new ("(");
  g_autofree char *self_type = g_strdup_printf ("%s *", class_name);
  g_autofree char *user = g_strdup_printf ("%s *", user_type);

  append_param (s, swapped ? user : self_type, swapped ? user_name : "self");
  for (guint i = 0; i < query->n_params; i++) {
    g_autofree char *type = c_type (query->param_types[i]);
    g_autofree char *name = g_strdup_printf ("arg%u", i + 1);

    append_param (s, type, name);
  }
  append_param (s, swapped ? self_type : user, swapped ? "self" : user_name);

  g_string_append_c (s, ')');
  return g_string_free (s, FALSE);
}

char *
gtkintro_signal_signature (const char *class_name, const char *signal, GError **error)
{
  GSignalQuery query;
  g_autofree char *ret = NULL;
  g_autofree char *params = NULL;
  GString *s;

  if (!query_signal (class_name, signal, &query, error))
    return NULL;

  ret = c_type (query.return_type);
  params = build_params (class_name, &query, FALSE, "void", "user_data");
  s = g_string_new (ret);
  g_string_append_c (s, ' ');
  g_string_append (s, params);
  /* "void *user_data" lesbarer als gpointer schreiben */
  g_string_replace (s, "void *user_data", "gpointer user_data", 1);
  return g_string_free (s, FALSE);
}

char *
gtkintro_handler_prototype (const char *class_name, const char *signal, gboolean swapped,
                            const char *user_type, const char *handler, GError **error)
{
  GSignalQuery query;
  g_autofree char *ret = NULL;
  g_autofree char *params = NULL;

  if (!query_signal (class_name, signal, &query, error))
    return NULL;

  ret = c_type (query.return_type);
  params = build_params (class_name, &query, swapped, user_type, "ui");
  return g_strdup_printf ("%s%s%s %s", ret, g_str_has_suffix (ret, "*") ? "" : " ", handler, params);
}
