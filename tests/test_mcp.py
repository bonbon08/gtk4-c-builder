#!/usr/bin/env python3
"""
Test des MCP-Servers über das echte Protokoll (JSON-RPC über stdin/stdout).
Prüft die Werkzeuge, Fehlermeldungen und dass der erzeugte Code kompiliert.

  test_mcp.py PFAD/ZU/gtkb-mcp
"""

import json
import os
import shutil
import subprocess
import sys
import tempfile

SERVER = sys.argv[1]
failures = 0


def check(condition, message):
    global failures
    if not condition:
        failures += 1
        print("FEHLER:", message)


class Mcp:
    def __init__(self):
        self.proc = subprocess.Popen([SERVER], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.next_id = 0

    def send(self, message):
        self.proc.stdin.write(json.dumps(message) + "\n")
        self.proc.stdin.flush()

    def request(self, method, params=None):
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        self.send(message)
        return json.loads(self.proc.stdout.readline())

    def tool(self, name, **arguments):
        result = self.request("tools/call", {"name": name, "arguments": arguments})["result"]
        return result["isError"], result["content"][0]["text"]

    def close(self):
        self.proc.stdin.close()
        return self.proc.wait()


def main():
    tmp = tempfile.mkdtemp(prefix="gtkb-mcp-test-")
    ui = os.path.join(tmp, "login_dialog.ui")
    mcp = Mcp()

    # Protokoll
    init = mcp.request("initialize", {"protocolVersion": "2025-03-26", "capabilities": {},
                                      "clientInfo": {"name": "test", "version": "1"}})
    check(init["result"]["protocolVersion"] == "2025-03-26", "Protokollversion wird übernommen")
    check("tools" in init["result"]["capabilities"], "tools-Fähigkeit fehlt")
    mcp.send({"jsonrpc": "2.0", "method": "notifications/initialized"})
    check(mcp.request("ping")["result"] == {}, "ping")
    tools = {t["name"] for t in mcp.request("tools/list")["result"]["tools"]}
    check({"create_ui", "add_widget", "connect_signal", "generate_code"} <= tools, "Werkzeugliste")
    check(mcp.request("gibts/nicht")["error"]["code"] == -32601, "unbekannte Methode")
    mcp.proc.stdin.write("{kein json\n")  # kaputte Zeile
    mcp.proc.stdin.flush()
    check(json.loads(mcp.proc.stdout.readline())["error"]["code"] == -32700, "Parse-Fehler")
    mcp.send([1, 2])  # gültiges JSON, aber keine Anfrage
    check(json.loads(mcp.proc.stdout.readline())["error"]["code"] == -32600, "ungültige Anfrage")

    # Aufbau einer Oberfläche
    err, _ = mcp.tool("add_widget", file=ui, **{"class": "GtkButton"})
    check(err, "add_widget ohne Datei muss fehlschlagen")
    err, text = mcp.tool("create_ui", file=ui, title="Anmelden", width=300, height=180)
    check(not err and "main_window" in text, "create_ui")
    err, _ = mcp.tool("create_ui", file=ui)
    check(err, "create_ui überschreibt nicht ohne overwrite")

    err, _ = mcp.tool("add_widget", file=ui, id="grid", **{"class": "GtkGrid"})
    check(not err, "Gitter einfügen")
    for wid, cls, props, layout in [
        ("lbl_user", "GtkLabel", {"label": "Benutzer"}, {"row": 0, "column": 0}),
        ("entry_user", "GtkEntry", {"hexpand": True}, {"row": 0, "column": 1}),
        ("lbl_pass", "GtkLabel", {"label": "Passwort"}, {"row": 1, "column": 0}),
        ("entry_pass", "GtkEntry", {"visibility": False}, {"row": 1, "column": 1}),
    ]:
        err, text = mcp.tool("add_widget", file=ui, parent="grid", id=wid, properties=props, layout=layout,
                             **{"class": cls})
        check(not err, f"{wid} einfügen: {text}")
    err, _ = mcp.tool("add_widget", file=ui, id="btn_login", properties={"label": "Anmelden"},
                      **{"class": "GtkButton"})
    check(not err, "Knopf einfügen")

    # Fehlerfälle
    err, text = mcp.tool("add_widget", file=ui, properties={"lable": "x"}, **{"class": "GtkButton"})
    check(err and "lable" in text, "Tippfehler in Eigenschaft wird erkannt")
    err, text = mcp.tool("add_widget", file=ui, id="btn_login", **{"class": "GtkButton"})
    check(err and "vergeben" in text, "doppelte ID wird erkannt")
    err, text = mcp.tool("add_widget", file=ui, parent="btn_login", **{"class": "GtkLabel"})
    check(err, "Knopf ist kein Container")
    err, text = mcp.tool("update_widget", file=ui, id="lbl_user", layout={"zeile": 1})
    check(err, "unbekannte Layout-Angabe")
    err, text = mcp.tool("connect_signal", file=ui, id="btn_login", signal="gibtsnicht", handler="h")
    check(err, "unbekanntes Signal")

    # Ändern, Verschieben, Signale
    err, text = mcp.tool("update_widget", file=ui, id="btn_login", new_id="btn_ok",
                         properties={"label": "OK", "tooltip-text": None})
    check(not err and "btn_ok" in text, "update_widget mit neuer ID")
    err, text = mcp.tool("move_widget", file=ui, id="btn_ok", parent="main_window", position=0)
    check(not err and text.index("btn_ok") < text.index("grid"), "move_widget an Position 0")
    err, text = mcp.tool("connect_signal", file=ui, id="btn_ok", signal="clicked", handler="on_ok_clicked")
    check(not err and "void on_ok_clicked (GtkButton *self, LoginDialog *ui)" in text, "Handler-Prototyp")
    err, text = mcp.tool("connect_signal", file=ui, id="entry_pass", signal="activate", handler="on_pass_activate")
    check(not err, "zweites Signal")
    err, text = mcp.tool("validate_ui", file=ui)
    check("Keine Probleme" in text, "validate_ui: " + text)
    err, text = mcp.tool("describe_widget", **{"class": "GtkGrid"})
    check(not err and "row" in text and "Signale" in text, "describe_widget")

    # Code erzeugen
    err, text = mcp.tool("generate_code", file=ui)
    check(not err and "LoginDialog *login_dialog_new (void);" in text, "generate_code: " + text[:200])
    check(os.path.exists(os.path.join(tmp, "login_dialog.c")), "login_dialog.c fehlt")

    # Der erzeugte Code muss mit Handlern kompilieren und linken
    cc = shutil.which("cc") or shutil.which("gcc")
    if cc and shutil.which("pkg-config"):
        main_c = os.path.join(tmp, "main.c")
        with open(main_c, "w") as f:
            f.write('#include "login_dialog.h"\n'
                    "void on_ok_clicked (GtkButton *self, LoginDialog *ui) { (void) self; (void) ui; }\n"
                    "void on_pass_activate (GtkEntry *self, LoginDialog *ui) { (void) self; (void) ui; }\n"
                    "int main (void) { gtk_init (); login_dialog_free (login_dialog_new ()); return 0; }\n")
        flags = subprocess.run(["pkg-config", "--cflags", "--libs", "gtk4"], capture_output=True,
                               text=True).stdout.split()
        build = subprocess.run([cc, "-Wall", "-Werror", "-o", os.path.join(tmp, "app"), main_c,
                                os.path.join(tmp, "login_dialog.c"), "-I", tmp] + flags,
                               capture_output=True, text=True)
        check(build.returncode == 0, "erzeugter Code kompiliert nicht:\n" + build.stderr)

    # Entfernen
    err, text = mcp.tool("disconnect_signal", file=ui, id="entry_pass")
    check(not err and "1 Signal" in text, "disconnect_signal")
    err, text = mcp.tool("remove_widget", file=ui, id="grid")
    check(not err and "entry_user" not in text, "remove_widget entfernt auch Kinder")

    check(mcp.close() == 0, "Server beendet sich sauber")
    shutil.rmtree(tmp)

    if failures:
        print(f"{failures} Fehler")
        sys.exit(1)
    print("MCP-Test bestanden")


if __name__ == "__main__":
    main()
