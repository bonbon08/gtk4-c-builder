# MCP-Server (`gtkb-mcp`)

`gtkb-mcp` ist ein [Model-Context-Protocol](https://modelcontextprotocol.io)-Server. Ein
KI-Assistent kann damit GTK-4-Oberflächen anlegen, bearbeiten, prüfen und den C-Code erzeugen –
mit denselben Regeln wie der Designer.

Der Server spricht JSON-RPC 2.0 über stdin/stdout (Transport „stdio“) und unterstützt die
Protokollversionen `2025-06-18`, `2025-03-26` und `2024-11-05`. Er hat keinen eigenen Zustand:
Jedes Werkzeug lädt die angegebene `.ui`-Datei, ändert sie und speichert sie.

## Einrichten

**Claude Code**

```sh
claude mcp add gtkb -- /pfad/zu/build/gtkb-mcp
# oder nach meson install:
claude mcp add gtkb -- gtkb-mcp
```

**Claude Desktop** und andere Clients (`mcpServers` in der Konfigurationsdatei):

```json
{
  "mcpServers": {
    "gtkb": { "command": "/usr/local/bin/gtkb-mcp" }
  }
}
```

Relative Dateipfade beziehen sich auf das Arbeitsverzeichnis, in dem der Client den Server
startet. Mit absoluten Pfaden ist man auf der sicheren Seite.

## Werkzeuge

| Werkzeug | Argumente | Wirkung |
| --- | --- | --- |
| `list_widget_types` | – | Alle Elemente mit Klasse, Name und ob sie Kinder aufnehmen |
| `describe_widget` | `class`, optional `signal` | Standard-Eigenschaften (Typ, Standard, erlaubte Werte), Layout-Angaben, alle Signale; mit `signal` die C-Signatur |
| `create_ui` | `file`, optional `title`, `width`, `height`, `window_id`, `overwrite` | Neue Datei mit leerem Fenster |
| `show_ui` | `file`, optional `format` (`tree`/`xml`) | Aufbau als Baum oder XML |
| `add_widget` | `file`, `class`, optional `parent`, `id`, `position`, `properties`, `layout` | Element einfügen; gibt die ID zurück |
| `update_widget` | `file`, `id`, optional `properties`, `layout`, `new_id` | Eigenschaften ändern (`null` entfernt), Layout, ID umbenennen |
| `remove_widget` | `file`, `id` | Element mit allen Kindern entfernen |
| `move_widget` | `file`, `id`, `parent`, optional `position` | In anderen Container oder an andere Position |
| `connect_signal` | `file`, `id`, `signal`, `handler`, optional `swapped`, `after` | Signal verbinden; gibt den C-Prototyp zurück |
| `disconnect_signal` | `file`, `id`, optional `signal`, `handler` | Verbindungen entfernen |
| `validate_ui` | `file` | Prüft Klassen, Eigenschaften, IDs, Signale |
| `generate_code` | `file`, optional `output_dir`, `prefix`, `type_name` | Schreibt `.h`/`.c` und gibt den Header zurück |

Eigenschaftswerte sind JSON-Text, -Zahlen oder -Wahrheitswerte. Eigenschaftsnamen werden gegen
GTK geprüft: Ein Tippfehler wie `lable` wird abgelehnt, statt eine kaputte Datei zu erzeugen.

Ohne `parent` landet ein neues Element im Fenster. Fenster und Rahmen bekommen dabei
automatisch eine Box, damit beliebig viele Elemente hineinpassen.

## Beispielsitzung

Was ein Assistent auf „Baue ein Login-Fenster“ hin aufruft:

```text
create_ui      { "file": "login.ui", "title": "Anmelden", "width": 320, "height": 180 }
add_widget     { "file": "login.ui", "class": "GtkGrid", "id": "grid" }
add_widget     { "file": "login.ui", "class": "GtkLabel", "parent": "grid", "id": "lbl_user",
                 "properties": { "label": "Benutzer" }, "layout": { "row": 0, "column": 0 } }
add_widget     { "file": "login.ui", "class": "GtkEntry", "parent": "grid", "id": "entry_user",
                 "properties": { "hexpand": true }, "layout": { "row": 0, "column": 1 } }
add_widget     { "file": "login.ui", "class": "GtkButton", "id": "btn_ok", "properties": { "label": "Anmelden" } }
connect_signal { "file": "login.ui", "id": "btn_ok", "signal": "clicked", "handler": "on_ok_clicked" }
generate_code  { "file": "login.ui" }
```

Antwort von `connect_signal`:

```text
clicked von #btn_ok ist mit on_ok_clicked verbunden.
Zu implementieren (nach generate_code im Header deklariert):

void on_ok_clicked (GtkButton *self, Login *ui)
{
}
```

Ein vollständiges, lauffähiges Skript, das über das Protokoll eine ganze App-Oberfläche baut,
ist [examples/notes/create-ui-with-mcp.py](../examples/notes/create-ui-with-mcp.py).

## Fehler

Fehler kommen als Werkzeug-Ergebnis mit `isError: true` und einer Meldung, die sagt, was zu tun
ist, z. B. `Kein Element mit ID 'btn' – show_ui zeigt alle IDs`. Protokollfehler (ungültiges
JSON, unbekannte Methode) werden als JSON-RPC-Fehler beantwortet.
