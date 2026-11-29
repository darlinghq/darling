#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test appkit_menu_key_equivalents and types its five keys into its window: Control-Command-S,
# Command-S, Option-Command-S, Control-S, Shift-Command-S (Command is the Super key, Option the Alt key).
#
#   KEYS_MODE=x11 [DISPLAY=:93]   appkit_menu_key_equivalents.sh <command that runs appkit_menu_key_equivalents>
#   KEYS_MODE=sway KEYS_INJECTOR=<injector>   as above on the headless sway named by $WAYLAND_DISPLAY and $SWAYSOCK
#
# X11 needs xdotool and a window manager. On sway the injector is virtual-keyboard-keys (see carbon_key_events.sh),
# which takes a pause in milliseconds and evdev key codes with 1 or 0 for press and release; it has the "us" keymap,
# unlike wtype, whose keymap of its own gives Shift-S the character "s". swaymsg is needed too.
set -u
mode=${KEYS_MODE:-x11}
work=$(mktemp -d)
out=$work/out
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
trap 'kill $pid 2>/dev/null; rm -rf "$work"' EXIT

for _ in $(seq 300); do grep -q '^READY' "$out" && break; sleep 0.1; done
grep -q '^READY' "$out" || { echo "FAIL: the test never became ready"; cat "$out"; exit 1; }
sleep 1

if [ "$mode" = x11 ]; then
    win=$(xdotool search --name '^menu-key-equivalents$' | head -1)
    [ -n "$win" ] || { echo "FAIL: no window"; cat "$out"; exit 1; }
    xdotool windowactivate --sync "$win" 2>/dev/null
    xdotool windowfocus --sync "$win" 2>/dev/null
    sleep 0.5
    key() { xdotool key --delay 120 "$@"; sleep 0.4; }
    key ctrl+super+s
    key super+s
    key alt+super+s
    key ctrl+s
    key shift+super+s
else
    swaymsg -q '[title="menu-key-equivalents"] focus'
    sleep 0.5
    # evdev codes: S 31, Left Control 29, Left Alt (Option) 56, Left Shift 42, Left Meta (Command) 125
    key() { "${KEYS_INJECTOR:?the key injector}" 100 "$@"; sleep 0.3; }
    key 29:1 125:1 31:1 31:0 125:0 29:0
    key 125:1 31:1 31:0 125:0
    key 56:1 125:1 31:1 31:0 125:0 56:0
    key 29:1 31:1 31:0 29:0
    key 42:1 125:1 31:1 31:0 125:0 42:0
fi

wait $pid
status=$?
cat "$out"
exit $status
