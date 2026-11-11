# Architektur

```
            ┌──────────────┐   ┌──────────────┐   ┌──────────────┐
            │ gtkb-designer│   │   gtkb-mcp   │   │   gtkbgen    │
            └──────┬───────┘   └──────┬───────┘   └──────┬───────┘
                   └──────────────┬───┴──────────────────┘
                          common/ (libgtkbcommon)
   uitree   – .ui lesen/schreiben, Modell (Objekte, Eigenschaften, Signale, Layout, rohes XML)
   catalog  – Elemente der Palette, Standard-Eigenschaften, Startwerte
   edit     – Regeln zum Einfügen/Verschieben (automatische Box, Gitterzellen, Positionen)
   gtkintro – Klassen, Eigenschaften und Signal-Signaturen direkt aus GTK (ohne Display)
   codegen  – erzeugt Header und Quelltext
```

Designer und MCP-Server benutzen dieselben Regeln aus `edit.c`, damit sich beide gleich
verhalten. `gtkintro` ruft `gtk_test_register_all_types()` auf und liest Signale mit
`g_signal_query()`; das funktioniert auch beim Bauen ohne Bildschirm.

## Modell

`UiDoc` enthält die Top-Level-Objekte (`UiNode`). Ein `UiNode` hat Klasse, ID, Eigenschaften,
Signale und Kinder (`UiChild`, mit den `<layout>`-Eigenschaften der Verbindung). Alles, was
das Modell nicht versteht, wird als rohes XML in `extras` aufbewahrt und unverändert wieder
ausgegeben – so gehen beim Bearbeiten keine Teile einer handgeschriebenen `.ui`-Datei verloren.

## Arbeitsfläche des Designers

Die Arbeitsfläche baut den Inhalt des Fensters mit `GtkBuilder` aus dem Modell (ohne Signale) und
setzt ihn in ein `GtkOverlay`. Jede ID wird auf das echte Widget abgebildet; Klicks werden mit
`gtk_widget_pick()` einem Element zugeordnet. Eine `GtkDrawingArea` darüber zeichnet Auswahl-,
Ziel- und Einfügemarkierung. Nach jeder Änderung wird der Inhalt neu gebaut.

## Tests

```sh
meson test -C build
```

| Test | Prüft |
| --- | --- |
| `model` | Lesen/Schreiben inklusive rohem XML, Fehler, Bearbeitungsregeln, Katalog |
| `codegen` | Header, Prototypen, Verbindungen, alle Fehlerfälle, GTK-Introspektion |
| `notes-store` | Speicher der Notizen-App |
| `gtkbgen-rejects-errors` | `gtkbgen` endet bei fehlerhafter Datei mit Fehler |
| `mcp` | Protokoll und alle Werkzeuge; der erzeugte Code wird kompiliert und gelinkt |
| `designer-gui` | Echtes Designer-Fenster: Palette, Treffer, Drag & Drop mit Position, Signale, Speichern |
| `notes-gui` | Notizen-App über ihre Signale bedient |

Die GUI-Tests laufen über `tests/run-gui.sh` in einem unsichtbaren Broadway-Display
(`gtk4-broadwayd`). Ist es nicht installiert, werden sie übersprungen.

Für Speicherfehler: `meson setup build-asan -Db_sanitize=address,undefined` und dort
`ASAN_OPTIONS=detect_leaks=0 meson test -C build-asan`.

## Ein neues Element in die Palette aufnehmen

1. In `common/catalog.c` einen Eintrag in `CLASSES` anlegen (Container? wie viele Kinder?).
2. Standard-Eigenschaften als `PropSpec`-Liste anlegen und in `CLASS_SPECS` eintragen.
3. Optional Startwerte in `INITIAL_PROPS`.

Designer und MCP-Server kennen das Element danach automatisch.
