#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window-less menu bar test: a pure 68k application (menubar1, see code1.s) with a SIZE resource that has acceptSuspendResumeEvents (its
# windows are windows of the window system) and no window of its own is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS. The menu bar is then the window of the window system along the top of the display. Once the program has
# made its menu this script presses the mouse on the title File, moves it down to the item Close and lets go: on X11 with xdotool, on
# Wayland (sway) with a virtual pointer. check_result.py checks that the program got the mouse-down, that FindWindow says inMenuBar for it,
# and that MenuSelect chose Close.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland and SWAYSOCK, in the environment).
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/MBAR1.out
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: menubar1: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
WLI=$HERE/../../../src/external/cocotron/tests/appkit-global-menu
if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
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
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/menubar1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/MBAR1.out" ] && break; sleep 1; done
INPUT=
if [ -s "$WORK/MBAR1.out" ]; then
	sleep 3
	# the menu bar's window: the one of the program, 22 points high, with its top left on the host display (X11), or the layer surface (Wayland)
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
		# a layer-shell surface along the top of the output, which keeps 22 points free: no toplevel in sway's tree, the workspace is
		# 22 points lower
		origin=$(swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("type") == "workspace" and n["rect"]["y"] == 22:
        print(n["rect"]["x"], 0); sys.exit()
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))')
		send() { echo "$*" >&"${WLINPUT[1]}"; read -r -t 5 ack <&"${WLINPUT[0]}"; }
		move() { send move $((OX + $2)) $((OY + $1)); }
		press() { send down; }
		release() { send up; }
	else
		origin=$(xwininfo -root -tree 2> /dev/null | awk '/ [0-9]+x22\+[0-9]+\+[0-9]+ / { split($0, a, " "); for (i in a) if (a[i] ~ /^[0-9]+x22\+/) { split(a[i], g, "+"); print g[2], g[3]; exit } }')
		move() { xdotool mousemove $((OX + $2)) $((OY + $1)); }
		press() { xdotool mousedown 1; }
		release() { xdotool mouseup 1; }
	fi
	if [ -n "$origin" ]; then
		read OX OY <<< "$origin"
		# drag(v1 h1 v2 h2): press at the first point of the menu bar, move in steps to the second, let go
		drag() {
			move $1 $2; sleep 0.3; press; sleep 0.3
			for s in 1 2 3 4 5; do move $(($1 + ($3 - $1) * s / 5)) $(($2 + ($4 - $2) * s / 5)); sleep 0.15; done
			sleep 0.3; release; sleep 1
		}
		drag 11 23 52 30		# the title File, then down to its second item, Close
		INPUT=input
	else
		echo "run.sh: the menu bar's window was not found" >&2
	fi
fi
for i in $(seq 40); do wait "$app" 2> /dev/null && break; sleep 1; kill -0 "$app" 2> /dev/null || break; done
if [ -n "${WLINPUT_PID:-}" ]; then
	echo quit >&"${WLINPUT[1]}"
	wait "$WLINPUT_PID" 2> /dev/null
fi
set -e
if [ -z "$INPUT" ]; then
	python3 -B -I "$HERE/check_result.py" "$WORK" || true
	echo "FAIL: menubar1: no mouse input was given"
	exit 1
fi
python3 -B -I "$HERE/check_result.py" "$WORK"
