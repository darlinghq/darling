#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The menu definition test: a pure 68k application (mdef1, see code1.s) with its own menu definition procedure is launched by the
# classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, with a SIZE resource that selects the classic
# screen (case screen: no acceptSuspendResumeEvents) or the windows of the window system (case windows). Once it has drawn its menu bar
# this script presses the mouse on the menu's title, moves it down to the second item and lets go: on X11 with xdotool, on Wayland
# (sway) with a virtual pointer. check_result.py checks the size, draw and choose messages the definition got, its port, and
# MenuSelect's result. The screen is 512x342 at scale 2; in the windows case the menu bar is the strip along the top of the
# application's window (X11 only: on Wayland the compositor places the menus, and the case checks the messages that need no input).
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland and SWAYSOCK, in the environment).
#
#   run.sh <scratch directory> screen|windows|disabled [model]   model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
WAYLAND=
[ "${DARLING_APPKIT_BACKEND:-}" = wayland ] && WAYLAND=1
case $CASE in
	screen) FLAGS=0080; HOLD=300 ;;
	disabled) FLAGS=0080; HOLD=300; export DISABLE_MENU=1 ;;
	windows) FLAGS=4080; HOLD=300; [ -n "$WAYLAND" ] && HOLD=0 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
SCALE=2
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS HOLD_PASSES=$HOLD "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/MDEF1.m1 "$WORK"/MDEF1.m2
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: mdef1: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
# On Wayland a virtual pointer (cocotron's tests/appkit-global-menu/wl-input.c), made before the application starts so that its seat
# has a pointer from the start
WLI=$HERE/../../../src/external/cocotron/tests/appkit-global-menu
if [ "$HOLD" != 0 ] && [ -n "$WAYLAND" ]; then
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
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mdef1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/MDEF1.m1" ] && break; sleep 1; done
INPUT=
if [ "$HOLD" != 0 ] && [ -s "$WORK/MDEF1.m1" ]; then
	sleep 2
	origin=
	if [ "$CASE" = windows ] && [ -z "$WAYLAND" ]; then
		# the menu bar along the top of the content of the window "mdef1w"; global coordinates are the display's
		wid=$(xdotool search --name '^mdef1w$' 2> /dev/null | head -1)
		[ -n "$wid" ] && origin=$(xwininfo -id "$wid" | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} END {print x, y}')
		SCALE=1
		move() { xdotool mousemove $((OX + $2 + 1)) $((OY + $1 + 1)); }
		press() { xdotool mousedown 1; }
		release() { xdotool mouseup 1; }
	elif [ -n "$WAYLAND" ]; then
		# the screen's window: its top left on the output
		origin=$(swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("name") == "mdef1" and n.get("pid"):
        print(n["rect"]["x"] + n["window_rect"]["x"], n["rect"]["y"] + n["window_rect"]["y"]); sys.exit()
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))')
		send() { echo "$*" >&"${WLINPUT[1]}"; read -r -t 5 ack <&"${WLINPUT[0]}"; }
		move() { send move $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { send down; }
		release() { send up; }
	else
		wid=$(xdotool search --name '^mdef1$' 2> /dev/null | head -1)
		[ -n "$wid" ] && origin=$(xwininfo -id "$wid" | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} END {print x, y}')
		move() { xdotool mousemove $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { xdotool mousedown 1; }
		release() { xdotool mouseup 1; }
	fi
	if [ -n "$origin" ]; then
		read OX OY <<< "$origin"
		# drag(v1 h1 v2 h2): press at the first point, move in steps to the second, let go
		drag() {
			move $1 $2; sleep 0.3; press; sleep 0.3
			for s in 1 2 3 4 5; do move $(($1 + ($3 - $1) * s / 5)) $(($2 + ($4 - $2) * s / 5)); sleep 0.15; done
			sleep 0.5; release; sleep 1
		}
		# the title, then down into the menu: its second item is 16 to 31 pixels below the top of the menu's rectangle, which is at
		# the bottom of the menu bar (20 pixels on the classic screen, 22 less the menu's padding of 4 in the menu bar window)
		if [ "$CASE" = windows ]; then drag 10 16 43 30; else drag 10 16 44 30; fi
		INPUT=input
	else
		echo "run.sh: the application's window was not found" >&2
	fi
fi
for i in $(seq 60); do [ -s "$WORK/MDEF1.m2" ] && break; sleep 1; done
wait "$app" 2> /dev/null
if [ -n "${WLINPUT_PID:-}" ]; then
	echo quit >&"${WLINPUT[1]}"
	wait "$WLINPUT_PID" 2> /dev/null
fi
set -e
if [ "$HOLD" != 0 ] && [ -z "$INPUT" ]; then
	python3 -B -I "$HERE/check_result.py" "$WORK" || true
	echo "FAIL: mdef1: no mouse input was given"
	exit 1
fi
python3 -B -I "$HERE/check_result.py" "$WORK" $INPUT ${DISABLE_MENU:+disabled}
