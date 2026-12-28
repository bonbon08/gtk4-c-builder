# Architecture

[Deutsch](../architecture.md) | **English**

```
            ┌──────────────┐   ┌──────────────┐   ┌──────────────┐
            │ gtkb-designer│   │   gtkb-mcp   │   │   gtkbgen    │
            └──────┬───────┘   └──────┬───────┘   └──────┬───────┘
                   └──────────────┬───┴──────────────────┘
                          common/ (libgtkbcommon)
   uitree   – read/write .ui, model (objects, properties, signals, layout, raw XML)
   catalog  – palette elements, standard properties, initial values
   edit     – rules for inserting/moving (automatic box, grid cells, positions)
   gtkintro – classes, properties and signal signatures directly from GTK (without a display)
   codegen  – generates header and source
```

The designer and the MCP server use the same rules from `edit.c`, so both behave the same way. `gtkintro` calls
`gtk_test_register_all_types()` and reads signals with `g_signal_query()`; this also works when building without a screen.

## Model

`UiDoc` contains the top-level objects (`UiNode`). A `UiNode` has a class, ID, properties, signals and children (`UiChild`, with the
`<layout>` properties of the connection). Everything the model does not understand is kept as raw XML in `extras` and written back
unchanged, so no part of a handwritten `.ui` file is lost when editing.

## Canvas of the designer

The canvas builds the window contents from the model with `GtkBuilder` (without signals) and places them in a `GtkOverlay`. Each ID is
mapped to the real widget; clicks are assigned to an element with `gtk_widget_pick()`. A `GtkDrawingArea` on top draws the selection,
target and insertion markers. The contents are rebuilt after every change.

## Tests

```sh
meson test -C build
```

| Test | Checks |
| --- | --- |
| `model` | reading/writing including raw XML, errors, editing rules, catalogue |
| `codegen` | header, prototypes, connections, all error cases, GTK introspection |
| `notes-store` | storage of the notes app |
| `gtkbgen-rejects-errors` | `gtkbgen` exits with an error for a faulty file |
| `mcp` | protocol and all tools; the generated code is compiled and linked |
| `designer-gui` | real designer window: palette, hit testing, drag and drop with position, signals, saving |
| `notes-gui` | notes app operated through its signals |

The GUI tests run through `tests/run-gui.sh` in an invisible Broadway display (`gtk4-broadwayd`). If it is not installed, they are skipped.

To look for memory errors: `meson setup build-asan -Db_sanitize=address,undefined`, then
`ASAN_OPTIONS=detect_leaks=0 meson test -C build-asan`.

## Adding a new element to the palette

1. Add an entry to `CLASSES` in `common/catalog.c` (is it a container? how many children?).
2. Create the standard properties as a `PropSpec` list and register it in `CLASS_SPECS`.
3. Optionally add initial values in `INITIAL_PROPS`.

The designer and the MCP server then know the element automatically.
