#!/usr/bin/env python3
"""
Erzeugt notes.ui ausschließlich über den MCP-Server gtkb-mcp.

Das Skript spricht dasselbe Protokoll wie ein KI-Assistent (JSON-RPC über
stdin/stdout) und zeigt damit, wie man den Server benutzt.

  python3 create-ui-with-mcp.py [PFAD/ZU/gtkb-mcp]
"""

import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SERVER = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "build", "gtkb-mcp")
UI = os.path.join(HERE, "notes.ui")


class McpClient:
    def __init__(self, command):
        self.proc = subprocess.Popen([command], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.next_id = 0

    def request(self, method, params=None):
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        self.proc.stdin.write(json.dumps(message) + "\n")
        self.proc.stdin.flush()
        return json.loads(self.proc.stdout.readline())

    def notify(self, method):
        self.proc.stdin.write(json.dumps({"jsonrpc": "2.0", "method": method}) + "\n")
        self.proc.stdin.flush()

    def tool(self, name, **arguments):
        result = self.request("tools/call", {"name": name, "arguments": arguments})["result"]
        text = result["content"][0]["text"]
        if result["isError"]:
            raise SystemExit(f"{name} fehlgeschlagen: {text}")
        return text

    def close(self):
        self.proc.stdin.close()
        self.proc.wait()


def widget(mcp, cls, wid, parent=None, **props):
    args = {"file": UI, "class": cls, "id": wid, "properties": props}
    if parent:
        args["parent"] = parent
    mcp.tool("add_widget", **args)


def main():
    mcp = McpClient(SERVER)
    mcp.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                               "clientInfo": {"name": "create-ui-with-mcp", "version": "1"}})
    mcp.notify("notifications/initialized")

    mcp.tool("create_ui", file=UI, title="Notizen", width=520, height=560, overwrite=True)

    # Senkrechte Inhalts-Box mit Rand; alles Weitere landet automatisch darin
    widget(mcp, "GtkBox", "content", orientation="vertical", spacing=8,
           **{"margin-start": 12, "margin-end": 12, "margin-top": 12, "margin-bottom": 12})

    # Kopfzeile: Titel, Speichern, Neu
    widget(mcp, "GtkBox", "toolbar", "content", orientation="horizontal", spacing=6)
    widget(mcp, "GtkEntry", "entry_title", "toolbar", **{"placeholder-text": "Titel der Notiz", "hexpand": True})
    widget(mcp, "GtkButton", "btn_save", "toolbar", label="Speichern", **{"tooltip-text": "Notiz speichern (Enter im Titel)"})
    widget(mcp, "GtkButton", "btn_new", "toolbar", label="Neu")

    # Text der Notiz
    widget(mcp, "GtkScrolledWindow", "scroll_body", **{"min-content-height": 140, "has-frame": True, "vexpand": True})
    widget(mcp, "GtkTextView", "text_body", "scroll_body", **{"wrap-mode": "word", "top-margin": 6,
                                                               "bottom-margin": 6, "left-margin": 6,
                                                               "right-margin": 6})

    # Liste der gespeicherten Notizen
    widget(mcp, "GtkLabel", "lbl_list", label="<b>Gespeicherte Notizen</b>", **{"use-markup": True, "xalign": 0})
    widget(mcp, "GtkScrolledWindow", "scroll_list", **{"min-content-height": 160, "has-frame": True, "vexpand": True})
    widget(mcp, "GtkListBox", "list_notes", "scroll_list")

    # Fußzeile: Löschen und Status
    widget(mcp, "GtkBox", "footer", orientation="horizontal", spacing=6)
    widget(mcp, "GtkButton", "btn_delete", "footer", label="Löschen", sensitive=False)
    widget(mcp, "GtkLabel", "lbl_status", "footer", label="", hexpand=True, xalign=1)

    # Signale
    for wid, signal, handler in [
        ("btn_save", "clicked", "on_save_clicked"),
        ("entry_title", "activate", "on_title_activate"),
        ("btn_new", "clicked", "on_new_clicked"),
        ("btn_delete", "clicked", "on_delete_clicked"),
        ("list_notes", "row-selected", "on_note_selected"),
    ]:
        mcp.tool("connect_signal", file=UI, id=wid, signal=signal, handler=handler)

    print(mcp.tool("validate_ui", file=UI).strip())
    print(mcp.tool("show_ui", file=UI))
    mcp.close()


if __name__ == "__main__":
    main()
