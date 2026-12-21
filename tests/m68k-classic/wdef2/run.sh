#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window definition drawing test: a pure 68k application (wdef2, see code1.s) with its own window definition function (wdef.s) is
# launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, with a SIZE resource without
# acceptSuspendResumeEvents (the classic screen); check_result.py checks the screen's pixels (the definition's frames), the regions
# the definition calculated, FindWindow (the definition's wHit) and, with the mouse (this script clicks A's close box once the application
# waits for it: on X11 with xdotool, on Wayland (sway) with a virtual pointer), TrackGoAway. The screen is 512x342 at scale 2.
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
SCALE=2
mkdir -p "$WORK"
SIZE_FLAGS=0080 HOLD_PASSES=300 "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/WDEF2.r1 "$WORK"/WDEF2.r2
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: wdef2: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
# On Wayland a virtual pointer (cocotron's tests/appkit-global-menu/wl-input.c), made before the application starts so that its seat
# has a pointer from the start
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
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/wdef2" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/WDEF2.r1" ] && break; sleep 1; done
INPUT=
if [ -s "$WORK/WDEF2.r1" ]; then
	sleep 2
	# the screen's window: its top left on the host display
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
		origin=$(swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("name") == "wdef2" and n.get("pid"):
        print(n["rect"]["x"] + n["window_rect"]["x"], n["rect"]["y"] + n["window_rect"]["y"]); sys.exit()
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))')
		send() { echo "$*" >&"${WLINPUT[1]}"; read -r -t 5 ack <&"${WLINPUT[0]}"; }
		move() { send move $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { send down; }
		release() { send up; }
	else
		wid=$(xdotool search --name '^wdef2$' 2> /dev/null | head -1)
		[ -n "$wid" ] && origin=$(xwininfo -id "$wid" | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} END {print x, y}')
		move() { xdotool mousemove $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { xdotool mousedown 1; }
		release() { xdotool mouseup 1; }
	fi
	if [ -n "$origin" ]; then
		read OX OY <<< "$origin"
		move 60 66; sleep 1
		press; sleep 0.5; release		# A's close box: a click
		INPUT=input
	else
		echo "run.sh: the screen's window was not found" >&2
	fi
fi
for i in $(seq 60); do [ -s "$WORK/WDEF2.r2" ] && break; sleep 1; done
wait "$app" 2> /dev/null
if [ -n "${WLINPUT_PID:-}" ]; then
	echo quit >&"${WLINPUT[1]}"
	wait "$WLINPUT_PID" 2> /dev/null
fi
set -e
if [ -z "$INPUT" ]; then
	python3 -B -I "$HERE/check_result.py" "$WORK" || true
	echo "FAIL: wdef2: no mouse input was given"
	exit 1
fi
python3 -B -I "$HERE/check_result.py" "$WORK" input
