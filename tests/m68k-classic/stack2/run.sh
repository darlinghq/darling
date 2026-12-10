#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window focus test: a pure 68k application (stack2, a SIZE resource without the 32-bit flag, so a 24-bit application) is launched by the
# classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It makes window A in front and window B behind all the
# windows, then waits for a mouse click, which this script makes with xdotool in the part of B that A does not cover, and never calls SelectWindow.
# The click is a click on a window behind the front one: the program gets the mouse-down event for B (FindWindow says inContent and names B)
# and, as the program did not select it, A stays the front window and B stays behind A on the screen. The script reads the window system's
# stacking order (X11: _NET_CLIENT_LIST_STACKING of the window manager) after the click, and check_result.py checks both.
# Needs an X server with an EWMH window manager and xdotool (DISPLAY in the environment); on Wayland no click can be made from here and the
# script prints SKIP.
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040 (the application is
#                                           24-bit whatever the model)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0), FAIL or SKIP.
set -e
if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ] || [ -z "${DISPLAY:-}" ] || ! command -v xdotool > /dev/null; then
	echo "SKIP: stack2 needs an X server, an EWMH window manager and xdotool"
	exit 0
fi
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
HOLD_PASSES=${HOLD_PASSES:-300} "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/STACK2.result" "$WORK/stacking.txt"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/stack2" > "$WORK/run.log" 2>&1 &
app=$!
# wait for both windows, then click in the part of the back window that the front window does not cover (its right edge)
for i in $(seq 90); do
	xwininfo -name back > "$WORK/back.txt" 2> /dev/null && xwininfo -name front > /dev/null 2>&1 && break
	sleep 1
done
sleep 2
x=$(sed -n 's/.*Absolute upper-left X: *//p' "$WORK/back.txt")
y=$(sed -n 's/.*Absolute upper-left Y: *//p' "$WORK/back.txt")
w=$(sed -n 's/.*Width: *//p' "$WORK/back.txt")
h=$(sed -n 's/.*Height: *//p' "$WORK/back.txt")
if [ -n "$x" ] && [ -n "$w" ]; then
	xdotool mousemove $((x + w - 30)) $((y + h / 2)) click 1
fi
for i in $(seq 30); do [ -s "$WORK/STACK2.result" ] && break; sleep 1; done
sleep 3
: > "$WORK/stacking.txt"
ids=$(xprop -root _NET_CLIENT_LIST_STACKING 2> /dev/null | sed -n 's/.*# //p' | tr -d ',')
for id in $ids; do
	xprop -id "$id" _NET_WM_NAME 2> /dev/null | sed -n 's/^_NET_WM_NAME.* = "\(.*\)"$/\1/p'
done > "$WORK/stacking.txt"
kill "$app" 2> /dev/null
wait "$app" 2> /dev/null
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/STACK2.result" "$WORK/stacking.txt"
