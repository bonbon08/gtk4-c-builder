# Designer (`gtkb-designer`)

[Deutsch](../designer.md) | **English**

```sh
gtkb-designer               # empty document
gtkb-designer dialog.ui     # open a file
```

![Designer](../images/designer.png)

The interface is in German; labels are given below with a translation.

## Layout

| Area | Contents |
| --- | --- |
| Left: **Elemente** (elements) | All elements of the palette. Drag them to the canvas or double-click (inserts into the selected container). |
| Centre: **Arbeitsfläche** (canvas) | The live window at its configured size (`Breite`/`Höhe`, width/height). Click to select (blue frame), drag to move. |
| Right: **Eigenschaften** (properties) | ID, grid position, signals, standard properties and further properties of the selected element. |

## Dropping elements

- The first element is always a **window**.
- In GTK, windows and frames only hold one child. The designer therefore automatically creates a vertical **box** with the first
  element. Everything else goes into this box, even if you drop it on empty space in the window.
- If the first element you put in the window is itself a box or grid, it becomes the content.
- In a box, a green line shows **where** the element will be inserted. The target container has a dashed green outline.
- In a **grid**, new elements are placed in the first free cell of a two-column layout; row and column can then be changed under
  "Position im Gitter" (Position in the grid).
- A **scroll area** receives its child directly (e.g. a text area), because it needs a scrollable element.
- Empty containers are shown with a dashed outline so that you can hit them.

## Properties

Each standard property has a checkbox. Only checked properties are written to the `.ui` file; all others keep the GTK default. Under
**Weitere Eigenschaften** (Further properties) you can enter any GTK property of the class (e.g. `css-classes`, `max-width-chars`).

The **ID** is the name of the field in the generated struct. It must be a valid and unique C identifier; otherwise the field is marked red.

## Signals

"Signal hinzufügen" (Add signal) creates a connection. The list contains all signals of the class (read directly from GTK, including
parent classes). Below each row is the C prototype you have to implement, e.g.

```c
void on_save_clicked (GtkButton *self, Notes *ui)
```

The type name (`Notes`) is derived from the file name (`notes.ui`).

## Keyboard shortcuts

| Shortcut | Action |
| --- | --- |
| Ctrl+N | new |
| Ctrl+O | open |
| Ctrl+S | save |
| Ctrl+Shift+S | save as |
| Ctrl+E | generate code (next to the `.ui` file) |
| Ctrl+P | preview as a real window (without signals) |
| Del | remove the selected element |

With unsaved changes (• in the title), the designer asks before New, Open and Close.
