# MCP server (`gtkb-mcp`)

[Deutsch](../mcp.md) | **English**

`gtkb-mcp` is a [Model Context Protocol](https://modelcontextprotocol.io) server. With it, an AI assistant can create, edit and check
GTK 4 interfaces and generate the C code, using the same rules as the designer.

The server speaks JSON-RPC 2.0 over stdin/stdout (transport "stdio") and supports the protocol versions `2025-06-18`, `2025-03-26` and
`2024-11-05`. It has no state of its own: each tool loads the given `.ui` file, changes it and saves it.

## Setup

**Claude Code**

```sh
claude mcp add gtkb -- /path/to/build/gtkb-mcp
# or after meson install:
claude mcp add gtkb -- gtkb-mcp
```

**Claude Desktop** and other clients (`mcpServers` in the configuration file):

```json
{
  "mcpServers": {
    "gtkb": { "command": "/usr/local/bin/gtkb-mcp" }
  }
}
```

Relative file paths refer to the working directory in which the client starts the server. Absolute paths are the safe choice.

## Tools

| Tool | Arguments | Effect |
| --- | --- | --- |
| `list_widget_types` | – | all elements with class, name and whether they take children |
| `describe_widget` | `class`, optional `signal` | standard properties (type, default, allowed values), layout settings, all signals; with `signal`, the C signature |
| `create_ui` | `file`, optional `title`, `width`, `height`, `window_id`, `overwrite` | new file with an empty window |
| `show_ui` | `file`, optional `format` (`tree`/`xml`) | structure as a tree or XML |
| `add_widget` | `file`, `class`, optional `parent`, `id`, `position`, `properties`, `layout` | insert an element; returns the ID |
| `update_widget` | `file`, `id`, optional `properties`, `layout`, `new_id` | change properties (`null` removes), layout, rename the ID |
| `remove_widget` | `file`, `id` | remove an element with all its children |
| `move_widget` | `file`, `id`, `parent`, optional `position` | move to another container or position |
| `connect_signal` | `file`, `id`, `signal`, `handler`, optional `swapped`, `after` | connect a signal; returns the C prototype |
| `disconnect_signal` | `file`, `id`, optional `signal`, `handler` | remove connections |
| `validate_ui` | `file` | check classes, properties, IDs, signals |
| `generate_code` | `file`, optional `output_dir`, `prefix`, `type_name` | write `.h`/`.c` and return the header |

Property values are JSON strings, numbers or booleans. Property names are checked against GTK: a typo such as `lable` is rejected
instead of producing a broken file.

Without `parent`, a new element goes into the window. Windows and frames automatically get a box so that any number of elements fit.

## Example session

What an assistant calls for "Build a login window":

```text
create_ui      { "file": "login.ui", "title": "Sign in", "width": 320, "height": 180 }
add_widget     { "file": "login.ui", "class": "GtkGrid", "id": "grid" }
add_widget     { "file": "login.ui", "class": "GtkLabel", "parent": "grid", "id": "lbl_user",
                 "properties": { "label": "User" }, "layout": { "row": 0, "column": 0 } }
add_widget     { "file": "login.ui", "class": "GtkEntry", "parent": "grid", "id": "entry_user",
                 "properties": { "hexpand": true }, "layout": { "row": 0, "column": 1 } }
add_widget     { "file": "login.ui", "class": "GtkButton", "id": "btn_ok", "properties": { "label": "Sign in" } }
connect_signal { "file": "login.ui", "id": "btn_ok", "signal": "clicked", "handler": "on_ok_clicked" }
generate_code  { "file": "login.ui" }
```

Response of `connect_signal` (the server answers in German: the signal is connected, and this function is to be implemented):

```text
clicked von #btn_ok ist mit on_ok_clicked verbunden.
Zu implementieren (nach generate_code im Header deklariert):

void on_ok_clicked (GtkButton *self, Login *ui)
{
}
```

A complete, runnable script that builds a whole app interface through the protocol is
[examples/notes/create-ui-with-mcp.py](../../examples/notes/create-ui-with-mcp.py).

## Errors

Errors are returned as a tool result with `isError: true` and a German message saying what to do, e.g.
`Kein Element mit ID 'btn' – show_ui zeigt alle IDs` (no element with ID 'btn'; show_ui lists all IDs). Protocol errors (invalid JSON,
unknown method) are answered as JSON-RPC errors.
