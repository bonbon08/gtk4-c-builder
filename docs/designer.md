# Designer (`gtkb-designer`)

```sh
gtkb-designer               # leeres Dokument
gtkb-designer dialog.ui     # Datei öffnen
```

![Designer](images/designer.png)

## Aufbau

| Bereich | Inhalt |
| --- | --- |
| Links – **Elemente** | Alle Elemente der Palette. Ziehen auf die Arbeitsfläche oder doppelklicken (fügt in den ausgewählten Container ein). |
| Mitte – **Arbeitsfläche** | Das Fenster live, in seiner eingestellten Größe (`Breite`/`Höhe`). Klick wählt aus (blauer Rahmen), Ziehen verschiebt. |
| Rechts – **Eigenschaften** | ID, Gitter-Position, Signale, Standard-Eigenschaften und weitere Eigenschaften des ausgewählten Elements. |

## Elemente ablegen

- Das erste Element ist immer ein **Fenster**.
- Fenster und Rahmen nehmen in GTK nur ein Kind auf. Der Designer legt deshalb beim ersten
  Element automatisch eine senkrechte **Box** an. Alles Weitere landet in dieser Box, auch wenn
  du auf den freien Platz im Fenster ziehst.
- Legst du als erstes Element selbst eine Box oder ein Gitter ins Fenster, wird dieses der Inhalt.
- In einer Box zeigt eine grüne Linie, **an welcher Stelle** das Element eingefügt wird. Der
  Ziel-Container ist grün gestrichelt umrandet.
- Im **Gitter** werden neue Elemente in die erste freie Zelle eines Rasters mit zwei Spalten gesetzt;
  Zeile und Spalte lassen sich danach unter „Position im Gitter“ ändern.
- Ein **Scrollbereich** bekommt sein Kind direkt (z. B. Textbereich), weil er ein scrollbares
  Element braucht.
- Leere Container werden gestrichelt angezeigt, damit man sie treffen kann.

## Eigenschaften

Jede Standard-Eigenschaft hat eine Checkbox. Nur angekreuzte Eigenschaften werden in die
`.ui`-Datei geschrieben, alle anderen behalten den GTK-Standardwert. Unter
**Weitere Eigenschaften** lassen sich beliebige GTK-Eigenschaften der Klasse eintragen
(z. B. `css-classes`, `max-width-chars`).

Die **ID** ist der Name des Feldes in der erzeugten Struktur. Sie muss ein gültiger
C-Bezeichner und eindeutig sein; sonst wird das Feld rot markiert.

## Signale

„Signal hinzufügen“ legt eine Verbindung an. Die Liste enthält alle Signale der Klasse
(direkt aus GTK gelesen, inklusive Elternklassen). Unter jeder Zeile steht der C-Prototyp,
den du implementieren musst, z. B.

```c
void on_save_clicked (GtkButton *self, Notes *ui)
```

Der Typname (`Notes`) ergibt sich aus dem Dateinamen (`notes.ui`).

## Tastenkürzel

| Kürzel | Aktion |
| --- | --- |
| Strg+N | Neu |
| Strg+O | Öffnen |
| Strg+S | Speichern |
| Strg+Umschalt+S | Speichern unter |
| Strg+E | Code erzeugen (neben der `.ui`-Datei) |
| Strg+P | Vorschau als echtes Fenster (ohne Signale) |
| Entf | Ausgewähltes Element entfernen |

Bei ungespeicherten Änderungen (• im Titel) fragt der Designer vor Neu, Öffnen und Schließen nach.
