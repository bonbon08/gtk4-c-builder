# Erzeugter Code (`gtkbgen`)

```
gtkbgen [-o DIR] [-p PRÄFIX] [-t TYP] [-q] DATEI.ui
```

| Option | Standard | Bedeutung |
| --- | --- | --- |
| `-o`, `--output-dir` | aktuelles Verzeichnis | Wohin `PRÄFIX.h` und `PRÄFIX.c` geschrieben werden |
| `-p`, `--prefix` | aus dem Dateinamen (`login-dialog.ui` → `login_dialog`) | Dateiname und Funktionspräfix |
| `-t`, `--type` | aus dem Präfix (`login_dialog` → `LoginDialog`) | Name der Struktur |
| `-q`, `--quiet` | – | Keine Ausgabe außer Fehlern (für Build-Systeme) |

Ohne `-q` gibt `gtkbgen` die Handler aus, die du implementieren musst. Bei Fehlern endet es mit
Exit-Code 1 und einer Meldung wie `ID 'int' ist kein gültiger C-Bezeichner`.

## Header

Für `login_dialog.ui` mit einem Knopf `btn_ok` (Signal `clicked` → `on_ok_clicked`):

```c
typedef struct _LoginDialog LoginDialog;

struct _LoginDialog {
  GtkBuilder *builder;
  gpointer user_data;  /* frei für eigene Daten, z. B. den Zustand der Anwendung */

  GtkWindow *main_window;
  GtkGrid *grid;
  GtkEntry *entry_user;
  GtkButton *btn_ok;
};

/* Lädt die Oberfläche und verbindet alle Signale. Freigeben mit login_dialog_free(). */
LoginDialog *login_dialog_new (void);
/* Schließt die Fenster der Oberfläche und gibt alles frei. */
void login_dialog_free (LoginDialog *ui);

/* Signal-Handler – diese Funktionen musst du in deinem Code implementieren. */
void on_ok_clicked (GtkButton *self, LoginDialog *ui);
```

- Jedes Element **mit ID** wird ein Feld mit seinem echten Typ (`GtkEntry *`, nicht `GtkWidget *`).
- Die Felder gehören der Oberfläche; sie sind gültig bis `…_free()`.
- `user_data` gehört dir, z. B. für einen Zeiger auf den Zustand deiner Anwendung.

## Signal-Handler

Die Prototypen werden aus GTK gelesen (Signal-Signatur der Klasse) und haben immer diese Form:

```
Rückgabetyp HANDLER (Klasse *self, Signal-Argumente …, Typ *ui)
```

| `.ui` | Prototyp |
| --- | --- |
| `GtkButton` `clicked` | `void h (GtkButton *self, T *ui)` |
| `GtkSwitch` `state-set` | `gboolean h (GtkSwitch *self, gboolean arg1, T *ui)` |
| `GtkListBox` `row-selected` | `void h (GtkListBox *self, GtkListBoxRow *arg1, T *ui)` |
| `GtkWindow` `close-request` | `gboolean h (GtkWindow *self, T *ui)` |
| mit `swapped="yes"` | erstes und letztes Argument vertauscht: `void h (T *ui, …, GtkButton *self)` |

`after="yes"` verbindet mit `G_CONNECT_AFTER`. Weil die Prototypen im Header stehen, prüft der
Compiler die Signatur; fehlt ein Handler, meldet es der Linker.

Wird derselbe Handler für Signale mit unterschiedlicher Signatur benutzt, bricht `gtkbgen` mit
einer Meldung ab.

## Quelltext

Die `.c`-Datei enthält die Oberfläche als eingebetteten String (ohne `<signal>`-Elemente) und
verbindet die Signale selbst mit `g_signal_connect_data (…, ui, …)`. Zur Laufzeit wird keine
`.ui`-Datei gebraucht.

## Muster: Zustand der Anwendung

```c
typedef struct {
  Notes *ui;
  NotesStore *store;
} App;

void
on_save_clicked (GtkButton *self, Notes *ui)
{
  App *app = ui->user_data;
  /* … */
}

App *app = g_new0 (App, 1);
app->ui = notes_new ();
app->ui->user_data = app;
```

Ein vollständiges Beispiel ist [examples/notes](../examples/notes/notes-app.c).

## Prüfungen

`gtkbgen` (und der Designer beim „Code erzeugen“) bricht ab bei:

- IDs, die keine C-Bezeichner sind, doppelt vorkommen oder `builder` heißen,
- unbekannten GTK-Klassen,
- Signalen, die es bei der Klasse nicht gibt,
- Signalen an Elementen ohne ID,
- ungültigen Handler-Namen und Handlern mit widersprüchlichen Signaturen.
