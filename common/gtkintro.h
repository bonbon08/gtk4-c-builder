/*
 * gtkintro – liest Klassen und Signal-Signaturen direkt aus GTK
 *
 * Funktioniert ohne Display, daher auch beim Bauen (gtkbgen) nutzbar.
 */

#ifndef GTKINTRO_H
#define GTKINTRO_H

#include <glib.h>

void       gtkintro_init          (void);
gboolean   gtkintro_class_exists  (const char *class_name);
/* Gibt es die Eigenschaft? type_name (optional) bekommt den GType-Namen, z. B. "gchararray" */
gboolean   gtkintro_property_type (const char *class_name, const char *property, char **type_name);
/* Alle Signale der Klasse inkl. Elternklassen und Interfaces, sortiert (char*) */
GPtrArray *gtkintro_list_signals  (const char *class_name);
/* z. B. "gboolean (GtkSwitch *self, gboolean arg1, gpointer user_data)" */
char      *gtkintro_signal_signature (const char *class_name, const char *signal, GError **error);
/*
 * Prototyp eines Handlers, der mit user_type als letztem Argument verbunden wird,
 * z. B. "void on_ok_clicked (GtkButton *self, Hello *ui)".
 */
char      *gtkintro_handler_prototype (const char *class_name, const char *signal, gboolean swapped,
                                       const char *user_type, const char *handler, GError **error);

#endif
