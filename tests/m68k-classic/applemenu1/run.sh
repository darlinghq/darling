#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The classic Apple menu test: a pure 68k application (applemenu1, see code1.s) with a SIZE resource without acceptSuspendResumeEvents
# (so the classic screen) is launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS.
# It makes its Apple menu (ID 1: "About applemenu1...", a separator, then AddResMenu with 'DRVR') and a File menu (ID 2 or 128: Quit), paints
# a window as large as the screen black, and waits for a mouse-down in the menu bar. This script presses the mouse on the Apple menu's
# title (after one of the bar with no menu down) and takes a picture of the screen's window on the host's display while the menu is down, moves along the bar to the title File
# and takes another, and lets go outside the menus; check_result.py checks the items the program reads back and that each menu that is
# down has only the program's items. On X11
# with xdotool and import, on Wayland (sway) with a virtual pointer and grim. The screen is 512x342 at scale 2.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland and SWAYSOCK, in the environment).
#
#   run.sh <scratch directory> first|id128 [model]   model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#     first: the File menu has ID 2, so the Apple menu is the first menu of the bar and no menu has ID 128
#     id128: the File menu has ID 128
#     hostfont: as id128, but the SIZE resource has acceptSuspendResumeEvents and the window is a document window, so the program is not on
#       the classic screen: its menu bar is a strip in the window, drawn in the host font. No mouse input: the script takes a picture of the
#       whole display (the strip above the black window) and check_result.py checks that the Apple menu's title is Darling's logo
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68000}
case $CASE in
	first) FILE_ID=2 ;;
	id128) FILE_ID=128 ;;
	hostfont) FILE_ID=128; export SIZE_FLAGS=4000 WIN_PROC=0 WIN_TOP=60 WIN_LEFT=30 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
SCALE=2
FILE_ID=$FILE_ID "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/hostbar.ppm "$WORK"/APPLE.m1 "$WORK"/APPLE.m2 "$WORK"/bar.ppm "$WORK"/held.ppm "$WORK"/held-file.ppm
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: applemenu1: the screen size cannot be written"; exit 1; }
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
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/applemenu1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/APPLE.m1" ] && break; sleep 1; done
if [ -s "$WORK/APPLE.m1" ] && [ "$CASE" = hostfont ]; then
	# not on the classic screen: the whole display, with the strip above the window's black content
	sleep 3
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
		grim -t ppm "$WORK/hostbar.ppm"
	else
		import -window root -depth 8 "ppm:$WORK/hostbar.ppm"
	fi
elif [ -s "$WORK/APPLE.m1" ]; then
	sleep 2
	# the screen's window: its top left on the host display
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
		origin=$(swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("name") == "applemenu1" and n.get("pid"):
        print(n["rect"]["x"] + n["window_rect"]["x"], n["rect"]["y"] + n["window_rect"]["y"]); sys.exit()
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))')
		send() { echo "$*" >&"${WLINPUT[1]}"; read -r -t 5 ack <&"${WLINPUT[0]}"; }
		move() { send move $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { send down; }
		release() { send up; }
		picture() { grim -t ppm -g "$OX,$OY $((512 * SCALE))x$((342 * SCALE))" "$WORK/$1"; }
	else
		wid=$(xdotool search --name '^applemenu1$' 2> /dev/null | head -1)
		[ -n "$wid" ] && origin=$(xwininfo -id "$wid" | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} END {print x, y}')
		move() { xdotool mousemove $((OX + $2 * SCALE + 1)) $((OY + $1 * SCALE + 1)); }
		press() { xdotool mousedown 1; }
		release() { xdotool mouseup 1; }
		picture() { import -window "$wid" -depth 8 "ppm:$WORK/$1"; }
	fi
	if [ -n "$origin" ]; then
		read OX OY <<< "$origin"
		# the menu bar with no menu down: the Apple menu's title is the first of the bar
		picture bar.ppm
		move 10 18; sleep 0.3; press; sleep 0.3
		for s in 1 2 3 4 5; do move 10 $((18 + s)); sleep 0.15; done
		sleep 2; picture held.ppm
		# along the bar to the title File
		for s in 1 2 3 4 5; do move 10 $((23 + 40 * s / 5)); sleep 0.15; done
		sleep 2; picture held-file.ppm
		move 200 400; sleep 0.5; release
	else
		echo "run.sh: the screen's window was not found" >&2
	fi
fi
wait "$app" 2> /dev/null
if [ -n "${WLINPUT_PID:-}" ]; then
	echo quit >&"${WLINPUT[1]}"
	wait "$WLINPUT_PID" 2> /dev/null
fi
set -e
python3 -B -I "$HERE/check_result.py" "$WORK" "$CASE"
