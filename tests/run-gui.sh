#!/bin/sh
# Führt einen GUI-Test in einem eigenen, unsichtbaren Broadway-Display aus.
# Ohne gtk4-broadwayd wird der Test übersprungen (Exit-Code 77).

command -v gtk4-broadwayd >/dev/null 2>&1 || { echo "gtk4-broadwayd fehlt – übersprungen"; exit 77; }

number=$(( 30 + $$ % 60 ))
gtk4-broadwayd ":$number" >/dev/null 2>&1 &
server=$!
trap 'kill $server 2>/dev/null' EXIT INT TERM
sleep 1

GDK_BACKEND=broadway BROADWAY_DISPLAY=":$number" GSK_RENDERER=cairo "$@"
