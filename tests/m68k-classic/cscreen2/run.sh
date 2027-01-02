#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The classic screen window test: a pure 68k application (cscreen2, see code1.s) is launched by the classic launcher in the guest of an
# installed Darling that has ppc in DARLING_EMU_GUESTS, and check_result.py checks what it recorded:
#   screen   a SIZE without acceptSuspendResumeEvents (the classic screen): the frames of the standard window definitions in the
#            screen's pixels, FindWindow on them, the window list and the update and activate events after SendBehind and HideWindow,
#            then (with the mouse, below) DragWindow, GrowWindow and TrackGoAway
#   windows  a SIZE with acceptSuspendResumeEvents (windows of the window system): the window list after SendBehind
# For the screen case this script moves the mouse in the screen's window once the application waits for it: on X11 with xdotool,
# on Wayland (sway) with a virtual pointer. The screen is 512x342 at scale 2.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland and SWAYSOCK, in the environment).
#
#   run.sh <scratch directory> <case> [model]   model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
case $CASE in
	screen) FLAGS=0000; HOLD=300 ;;
	windows) FLAGS=4000; HOLD=1 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
SCALE=2
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS HOLD_PASSES=$HOLD "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/CSCR2.p1 "$WORK"/CSCR2.p2 "$WORK"/CSCR2.p3
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: cscreen2: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
# On Wayland a virtual pointer (cocotron's tests/appkit-global-menu/wl-input.c), made before the application starts so that its seat
# has a pointer from the start
WLI=$HERE/../../../src/external/cocotron/tests/appkit-global-menu
if [ "$CASE" = screen ] && [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
	wayland-scanner client-header "$WLI/wl-input.xml" "$WORK/wl-input-client.h"
	wayland-scanner private-code "$WLI/wl-input.xml" "$WORK/wl-input-protocol.c"
	cc -I"$WORK" -o "$WORK/wl-input" "$WLI/wl-input.c" "$WORK/wl-input-protocol.c" $(pkg-config --cflags --libs wayland-client xkbcommon)
	read OW OH <<< "$(swaymsg -t get_outputs 2> /dev/null | python3 -I -c '
import json, sys
o = json.load(sys.stdin)[0]["current_mode"]; print(o["width"], o["height"])')"
	coproc WLINPUT { "$WORK/wl-input" "$OW" "$OH"; }
	read -r -t 10 ready <&"${WLINPUT[0]}"
fi
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cscreen2" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/CSCR2.p2" ] && break; sleep 1; done
INPUT=
if [ "$CASE" = screen ] && [ -s "$WORK/CSCR2.p2" ]; then
	sleep 2
	# the screen's window: its top left on the host display
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
		origin=$(swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("name") == "cscreen2" and n.get("pid"):
        print(n["rect"]["x"] + n["window_rect"]["x"], n["rect"]["y"] + n["window_rect"]["y"]); sys.exit()
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))')
		send() { echo "$*" >&"${WLINPUT[1]}"; read -r -t 5 ack <&"${WLINPUT[0]}"; }
		move() { send move $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { send down; }
		release() { send up; }
	else
		wid=$(xdotool search --name '^cscreen2$' 2> /dev/null | head -1)
		[ -n "$wid" ] && origin=$(xwininfo -id "$wid" | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} END {print x, y}')
		move() { xdotool mousemove $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { xdotool mousedown 1; }
		release() { xdotool mouseup 1; }
	fi
	if [ -n "$origin" ]; then
		read OX OY <<< "$origin"
		# drag(v1 h1 v2 h2): press at the first screen point, move in steps to the second, let go
		drag() {
			move $1 $2; sleep 0.3; press; sleep 0.3
			for s in 1 2 3 4 5; do move $(($1 + ($3 - $1) * s / 5)) $(($2 + ($4 - $2) * s / 5)); sleep 0.15; done
			sleep 0.3; release; sleep 1
		}
		drag 70 260 100 290		# Z's title bar: Z moves by (30, 30)
		drag 245 385 265 415		# Z's size box (now at its new place): 20 higher, 30 wider
		drag 100 202 100 202		# Z's close box: a click
		INPUT=input
	else
		echo "run.sh: the screen's window was not found" >&2
	fi
fi
for i in $(seq 60); do [ -s "$WORK/CSCR2.p3" ] && break; sleep 1; done
wait "$app" 2> /dev/null
if [ -n "${WLINPUT_PID:-}" ]; then
	echo quit >&"${WLINPUT[1]}"
	wait "$WLINPUT_PID" 2> /dev/null
fi
set -e
if [ "$CASE" = screen ] && [ -z "$INPUT" ]; then
	python3 -B -I "$HERE/check_result.py" "$WORK" "$CASE" || true
	echo "FAIL: cscreen2 (screen): no mouse input was given"
	exit 1
fi
python3 -B -I "$HERE/check_result.py" "$WORK" "$CASE" $INPUT
