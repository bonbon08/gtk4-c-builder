# Beispiel: Notizen

![Notizen](../../docs/images/notes.png)

Eine kleine, vollständige App, gebaut mit gtk4-c-builder:

| Datei | Inhalt |
| --- | --- |
| `notes.ui` | Oberfläche – **komplett über den MCP-Server erzeugt** |
| `create-ui-with-mcp.py` | Das Skript dazu: spricht das MCP-Protokoll wie ein KI-Assistent |
| `notes-app.c` | Logik: die Signal-Handler, deren Prototypen `gtkbgen` in `notes.h` erzeugt |
| `notes-store.c` | Speichern und Laden der Notizen (`~/.local/share/gtkb-notes/notes.ini`) |
| `main.c` | Startet die Anwendung |

`notes.h`/`notes.c` entstehen beim Bauen (siehe `meson.build`).

```sh
ninja -C build
build/examples/notes/gtkb-notes

# Oberfläche neu erzeugen (überschreibt notes.ui):
python3 examples/notes/create-ui-with-mcp.py build/gtkb-mcp
```

Bedienung: Titel und Text eingeben, „Speichern“ (oder Enter im Titel). Eine Notiz in der Liste
anklicken lädt sie; ändert man dann den Titel, wird sie umbenannt. „Neu“ leert die Felder,
„Löschen“ entfernt die ausgewählte Notiz.
