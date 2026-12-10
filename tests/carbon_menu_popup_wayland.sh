#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Driver of carbon_menu_popup_position on a headless sway: presses the title File of the strip of the window, with the
# persistent virtual pointer of the Wayland notes (wayland-pointer), and checks that the screen under the strip changed:
# the menu drops down inside the window, where the compositor put it. $WAYLAND_DISPLAY, $XDG_RUNTIME_DIR and $SWAYSOCK
# name the sway, $WAYLAND_POINTER the built pointer helper. Needs swaymsg, jq and grim.
#   carbon_menu_popup_wayland.sh <command that runs carbon_menu_popup_position>
# The program has to be built for an SDK from before Mac OS X 10.6 (-Wl,-sdk_version,10.5): see its header.
set -u
work=$(mktemp -d)
out=$work/out
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
mkfifo "$work/ptr"
sleep 600 > "$work/ptr" &
holder=$!
"${WAYLAND_POINTER:?the built virtual pointer}" < "$work/ptr" > "$work/ptr.log" 2>&1 &
pointer=$!
cleanup() { echo quit > "$work/ptr"; kill $pid $holder $pointer 2>/dev/null; rm -rf "$work"; }
trap cleanup EXIT

for _ in $(seq 300); do grep -q -E '^(READY|SKIP|FAIL)' "$out" && break; sleep 0.1; done
grep -q '^SKIP' "$out" && { cat "$out"; exit 0; }
grep -q '^READY' "$out" || { echo "FAIL: the test never became ready"; cat "$out"; exit 1; }
read -r _ ox oy < <(grep '^OFFSET' "$out")
rect=$(swaymsg -t get_tree | jq -r '.. | select(.name? == "carbon-menu-popup-position") | .rect | "\(.x) \(.y) \(.width) \(.height)"' | head -1)
[ -n "$rect" ] || { echo "FAIL: no window of the program in the compositor"; exit 1; }
read -r wx wy ww wh <<< "$rect"
sleep 1
# the area under the title File, inside the window
area="$((wx + ox)),$((wy + oy + 14)) 160x100"
grim -g "$area" -t ppm "$work/before.ppm"
echo "move $((wx + ox)) $((wy + oy))" > "$work/ptr"
sleep 0.5
echo press > "$work/ptr"
sleep 2
grim -g "$area" -t ppm "$work/after.ppm"
echo release > "$work/ptr"
sleep 0.5
if cmp -s "$work/before.ppm" "$work/after.ppm"; then
    echo "FAIL: nothing dropped down under the title File of the strip (window at $wx,$wy)"; cat "$out"
    exit 1
fi
echo "PASS: a menu dropped down under the title File of the strip of the window"
