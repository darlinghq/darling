#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The classic screen's desktop test: a pure 68k application (cscreen4, see code1.s) with a SIZE resource without
# acceptSuspendResumeEvents (so the classic screen) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. It draws its menu bar, then paints a window as large as the screen; check_result.py checks that the
# menu bar and the screen's corners stay in the screen's pixels. In the case menu the application then waits for a mouse-down in the
# menu bar: this script presses the mouse on the title File, moves it into the menu, takes a picture of the screen's window on the
# host's display while the mouse is held (the menu is down over the window) and lets go outside the menu; check_result.py checks the
# menu in the picture. On X11 with xdotool and import, on Wayland (sway) with a virtual pointer and grim. The screen is 512x342 at
# scale 2.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland and SWAYSOCK, in the environment).
#
#   run.sh <scratch directory> screen|menu [model]   model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
case $CASE in
	screen) FLAGS=0000; HOLD=0 ;;
	menu) FLAGS=0000; HOLD=300 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
mkdir -p "$WORK"
SCALE=2
SIZE_FLAGS=$FLAGS HOLD_PASSES=$HOLD "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/CSCR4.m1 "$WORK"/CSCR4.m2 "$WORK"/held.ppm
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: cscreen4: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
# On Wayland a virtual pointer (cocotron's tests/appkit-global-menu/wl-input.c), made before the application starts so that its seat
# has a pointer from the start
WLI=$HERE/../../../src/external/cocotron/tests/appkit-global-menu
if [ "$CASE" = menu ] && [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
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
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cscreen4" > "$WORK/run.log" 2>&1 &
app=$!
if [ "$CASE" = menu ]; then
	for i in $(seq 90); do [ -s "$WORK/CSCR4.m1" ] && break; sleep 1; done
	if [ -s "$WORK/CSCR4.m1" ]; then
		sleep 2
		# the screen's window: its top left on the host display
		if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
			origin=$(swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("name") == "cscreen4" and n.get("pid"):
        print(n["rect"]["x"] + n["window_rect"]["x"], n["rect"]["y"] + n["window_rect"]["y"]); sys.exit()
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))')
			send() { echo "$*" >&"${WLINPUT[1]}"; read -r -t 5 ack <&"${WLINPUT[0]}"; }
			move() { send move $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
			press() { send down; }
			release() { send up; }
			picture() { grim -t ppm -g "$OX,$OY $((512 * SCALE))x$((342 * SCALE))" "$WORK/held.ppm"; }
		else
			wid=$(xdotool search --name '^cscreen4$' 2> /dev/null | head -1)
			[ -n "$wid" ] && origin=$(xwininfo -id "$wid" | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} END {print x, y}')
			move() { xdotool mousemove $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
			press() { xdotool mousedown 1; }
			release() { xdotool mouseup 1; }
			picture() { import -window "$wid" -depth 8 "ppm:$WORK/held.ppm"; }
		fi
		if [ -n "$origin" ]; then
			read OX OY <<< "$origin"
			move 10 30; sleep 0.3; press; sleep 0.3
			for s in 1 2 3 4 5; do move $((10 + 30 * s / 5)) 40; sleep 0.15; done
			sleep 2; picture
			move 200 400; sleep 0.5; release
		else
			echo "run.sh: the screen's window was not found" >&2
		fi
	fi
fi
wait "$app" 2> /dev/null
if [ -n "${WLINPUT_PID:-}" ]; then
	echo quit >&"${WLINPUT[1]}"
	wait "$WLINPUT_PID" 2> /dev/null
fi
set -e
python3 -B -I "$HERE/check_result.py" "$WORK" "$CASE"
