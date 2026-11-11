/*
 * Kleinstes Beispiel: Die Oberfläche kommt komplett aus hello.ui,
 * hier steht nur die Logik.
 */

#include <gtk/gtk.h>
#include "hello.h"  /* von gtkbgen beim Bauen aus hello.ui erzeugt */

/* Prototyp steht in hello.h – der Compiler prüft die Signatur */
void
on_greet_clicked (GtkButton *self, Hello *ui)
{
  const char *name = gtk_editable_get_text (GTK_EDITABLE (ui->entry_name));
  g_autofree char *text = g_strdup_printf ("Hallo, %s!", name[0] != '\0' ? name : "Fremder");

  gtk_label_set_text (ui->lbl_status, text);
}

static void
on_activate (GtkApplication *app, gpointer data)
{
  Hello *ui = hello_new ();

  gtk_window_set_application (ui->main_window, app);
  g_object_set_data_full (G_OBJECT (app), "ui", ui, (GDestroyNotify) hello_free);
  gtk_window_present (ui->main_window);
}

int
main (int argc, char **argv)
{
  g_autoptr (GtkApplication) app = gtk_application_new ("io.github.bonbon08.GtkbHello",
                                                        G_APPLICATION_DEFAULT_FLAGS);

  g_signal_connect (app, "activate", G_CALLBACK (on_activate), NULL);
  return g_application_run (G_APPLICATION (app), argc, argv);
}
