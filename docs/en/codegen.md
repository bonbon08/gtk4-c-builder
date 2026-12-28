# Generated code (`gtkbgen`)

[Deutsch](../codegen.md) | **English**

```
gtkbgen [-o DIR] [-p PREFIX] [-t TYPE] [-q] FILE.ui
```

| Option | Default | Meaning |
| --- | --- | --- |
| `-o`, `--output-dir` | current directory | where `PREFIX.h` and `PREFIX.c` are written |
| `-p`, `--prefix` | from the file name (`login-dialog.ui` → `login_dialog`) | file name and function prefix |
| `-t`, `--type` | from the prefix (`login_dialog` → `LoginDialog`) | name of the struct |
| `-q`, `--quiet` | – | no output except errors (for build systems) |

Without `-q`, `gtkbgen` prints the handlers you have to implement. On errors it exits with code 1 and a German message such as
`ID 'int' ist kein gültiger C-Bezeichner` (ID 'int' is not a valid C identifier).

## Header

For `login_dialog.ui` with a button `btn_ok` (signal `clicked` → `on_ok_clicked`). The generated comments are in German in the
real file:

```c
typedef struct _LoginDialog LoginDialog;

struct _LoginDialog {
  GtkBuilder *builder;
  gpointer user_data;  /* free for your own data, e.g. the application state */

  GtkWindow *main_window;
  GtkGrid *grid;
  GtkEntry *entry_user;
  GtkButton *btn_ok;
};

/* Loads the interface and connects all signals. Free with login_dialog_free(). */
LoginDialog *login_dialog_new (void);
/* Closes the windows of the interface and frees everything. */
void login_dialog_free (LoginDialog *ui);

/* Signal handlers: you must implement these functions in your code. */
void on_ok_clicked (GtkButton *self, LoginDialog *ui);
```

- Every element **with an ID** becomes a field with its real type (`GtkEntry *`, not `GtkWidget *`).
- The fields belong to the interface; they are valid until `…_free()`.
- `user_data` belongs to you, for example for a pointer to your application state.

## Signal handlers

The prototypes are read from GTK (signal signature of the class) and always have this form:

```
RETURN_TYPE HANDLER (Class *self, signal arguments …, Type *ui)
```

| `.ui` | Prototype |
| --- | --- |
| `GtkButton` `clicked` | `void h (GtkButton *self, T *ui)` |
| `GtkSwitch` `state-set` | `gboolean h (GtkSwitch *self, gboolean arg1, T *ui)` |
| `GtkListBox` `row-selected` | `void h (GtkListBox *self, GtkListBoxRow *arg1, T *ui)` |
| `GtkWindow` `close-request` | `gboolean h (GtkWindow *self, T *ui)` |
| with `swapped="yes"` | first and last argument swapped: `void h (T *ui, …, GtkButton *self)` |

`after="yes"` connects with `G_CONNECT_AFTER`. Because the prototypes are in the header, the compiler checks the signature; if a
handler is missing, the linker reports it.

If the same handler is used for signals with different signatures, `gtkbgen` aborts with a message.

## Source file

The `.c` file contains the interface as an embedded string (without `<signal>` elements) and connects the signals itself with
`g_signal_connect_data (…, ui, …)`. No `.ui` file is needed at run time.

## Pattern: application state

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

A complete example is [examples/notes](../../examples/notes/notes-app.c).

## Checks

`gtkbgen` (and the designer's "Code erzeugen", generate code) aborts on:

- IDs that are not C identifiers, occur twice or are called `builder`,
- unknown GTK classes,
- signals the class does not have,
- signals on elements without an ID,
- invalid handler names and handlers with conflicting signatures.
