# gtk4-c-builder

**Deutsch** | [English](README.en.md)

**Oberflächen für GTK 4 zusammenklicken – und als fertige C-Bibliothek ins eigene Programm einbinden.**

*Build GTK 4 user interfaces visually (or let an AI assistant build them via MCP) and get a small, type-checked C module for your program.*

![Designer](docs/images/designer.png)

Statt Fenster, Knöpfe und Layouts von Hand in C zu schreiben, baust du die Oberfläche im Designer
(oder lässt sie von einem KI-Assistenten über den MCP-Server bauen). `gtkbgen` erzeugt daraus eine
`.h`/`.c`-Datei mit einer Struktur, in der jedes Element ein typisiertes Feld ist. Du schreibst nur
noch die Logik: was beim Klick passiert, was angezeigt wird.

```c
#include "notes.h"                     /* von gtkbgen erzeugt */

void on_save_clicked (GtkButton *self, Notes *ui)   /* Prototyp steht in notes.h */
{
  const char *title = gtk_editable_get_text (GTK_EDITABLE (ui->entry_title));
  gtk_label_set_text (ui->lbl_status, title);
}

/* … */
Notes *ui = notes_new ();
gtk_window_present (ui->main_window);
```

## Bestandteile

| Programm | Zweck |
| --- | --- |
| `gtkb-designer` | Visueller Builder: Elemente aus der Palette ins Fenster ziehen, Eigenschaften und Signale rechts einstellen. |
| `gtkbgen` | Erzeugt aus einer `.ui`-Datei `NAME.h` und `NAME.c` – auch automatisch beim Bauen. |
| `gtkb-mcp` | MCP-Server: KI-Assistenten (Claude Code, Claude Desktop, …) bauen damit Oberflächen und erzeugen den Code. |
| `gtkb-notes` | Beispiel-App „Notizen“, deren Oberfläche komplett über den MCP-Server entstanden ist. |

![Notizen-App](docs/images/notes.png)

## Schnellstart

Voraussetzungen: GTK ≥ 4.12, GLib ≥ 2.74, libxml2, json-glib (für den MCP-Server), Meson, Ninja, ein C-Compiler.

```sh
# Arch:   sudo pacman -S gtk4 libxml2 json-glib meson ninja gcc
# Debian/Ubuntu: sudo apt install libgtk-4-dev libxml2-dev libjson-glib-dev meson ninja-build gcc

git clone https://github.com/bonbon08/gtk4-c-builder.git
cd gtk4-c-builder
meson setup build
ninja -C build
meson test -C build          # 7 Tests, GUI-Tests laufen unsichtbar (Broadway)

build/gtkb-designer          # Designer starten
build/examples/notes/gtkb-notes
```

Installieren (nach `/usr/local`): `meson install -C build`.

## Arbeitsablauf

1. **Oberfläche bauen** – im Designer (`gtkb-designer`), über den MCP-Server oder von Hand als `.ui`-Datei.
2. **Code erzeugen** – im Designer „Code erzeugen“ (Strg+E), oder `gtkbgen -o src/ dialog.ui`.
   Am besten lässt du das dein Build-System bei jedem Bauen machen (siehe unten).
3. **Handler schreiben** – der Header listet alle Funktionen, die du implementieren musst, mit
   der richtigen Signatur. Fehlt eine, meldet der Linker es; ist die Signatur falsch, der Compiler.

### Einbinden mit Meson

```meson
gtkbgen = find_program('gtkbgen')
dialog_gen = custom_target('dialog-ui',
  input : 'dialog.ui',
  output : ['dialog.h', 'dialog.c'],
  command : [gtkbgen, '--quiet', '-o', '@OUTDIR@', '@INPUT@'])

executable('meinprogramm', ['main.c', dialog_gen], dependencies : dependency('gtk4'))
```

### Einbinden mit Make

```make
dialog.h dialog.c: dialog.ui
	gtkbgen --quiet $<
meinprogramm: main.c dialog.c dialog.h
	$(CC) -o $@ main.c dialog.c $$(pkg-config --cflags --libs gtk4)
```

## KI-Assistenten (MCP)

```sh
claude mcp add gtkb -- /pfad/zu/build/gtkb-mcp
```

Danach kann der Assistent z. B. „Baue mir ein Login-Fenster mit Benutzer, Passwort und
Anmelden-Knopf und erzeuge den C-Code“ selbst umsetzen. Werkzeuge, Konfiguration für andere
Clients und ein Beispiel stehen in [docs/mcp.md](docs/mcp.md).

## Dokumentation

- [Designer](docs/designer.md) – Bedienung, Tastenkürzel, Regeln beim Ablegen
- [Erzeugter Code](docs/codegen.md) – Struktur, Funktionen, Handler, `gtkbgen`-Optionen
- [MCP-Server](docs/mcp.md) – Einrichtung, alle Werkzeuge, Beispielsitzung
- [Architektur](docs/architecture.md) – Aufbau des Projekts, Tests, Erweitern
- [Beispiel „Notizen“](examples/notes/) – Oberfläche per MCP, Logik in `notes-app.c`

## Projektstruktur

```
common/     gemeinsamer Kern: .ui-Modell, Katalog, Bearbeitungsregeln, GTK-Introspektion, Codegen
designer/   gtkb-designer
tools/      gtkbgen
mcp/        gtkb-mcp
examples/   hello (kleinstes Beispiel), notes (Test-App)
tests/      Unit-, Protokoll- und GUI-Tests
docs/       Dokumentation
```

## Grenzen

- Die Arbeitsfläche zeigt das erste Fenster der Datei. Weitere Top-Level-Objekte bleiben erhalten,
  werden aber nicht angezeigt.
- Elemente, die das Modell nicht versteht (`<style>`, `<attributes>`, Menüs, eingebettete Objekte in
  Eigenschaften, `internal-child`), bleiben beim Speichern unverändert erhalten, sind im Designer aber
  nicht bearbeitbar.
- Handler bekommen immer die UI-Struktur als letztes Argument; das `object`-Attribut von
  `<signal>` wird beim erzeugten Code nicht ausgewertet.
- Eigene (nicht von GTK stammende) Widget-Klassen kennt der Generator nicht.
- Kein Rückgängig im Designer.

## Lizenz

MIT – siehe [LICENSE](LICENSE).
