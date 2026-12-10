#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The classic screen test: a pure 68k application (cscreen1, bundle signature CSC1) is launched by the classic launcher in the guest of an
# installed Darling that has ppc in DARLING_EMU_GUESTS, with the SIZE resource and the user's settings of the case, and check_result.py
# checks that it got the mode the case calls for (classic_screen.h):
#   nosize      no SIZE resource                                            the classic screen
#   noflag      a SIZE without acceptSuspendResumeEvents                    the classic screen
#   flag        a SIZE with acceptSuspendResumeEvents                       windows of the window system
#   app-on      flag, and ClassicScreen.CSC1 YES                            the classic screen
#   app-off     noflag, and ClassicScreen.CSC1 NO                           windows of the window system
#   global-on   flag, and ClassicScreen YES                                 the classic screen
#   global-off  nosize, and ClassicScreen NO                                windows of the window system
# The test sets ClassicScreenSize to 640x480 and takes its settings away at the end. On the classic screen it checks the window list, the
# desk, the stacking of the windows and their frames in the screen's pixels, FindWindow at global points, the local origin of a window
# and that the screen is the only window of the window system; with windows of the window system, that each window is one.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland and swaymsg, in the environment).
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
DOMAIN=org.darlinghq.classic
case $CASE in
	nosize) FLAGS=none; KEY=; VALUE=; MODE=screen ;;
	noflag) FLAGS=0000; KEY=; VALUE=; MODE=screen ;;
	flag) FLAGS=4000; KEY=; VALUE=; MODE=windows ;;
	app-on) FLAGS=4000; KEY=ClassicScreen.CSC1; VALUE=YES; MODE=screen ;;
	app-off) FLAGS=0000; KEY=ClassicScreen.CSC1; VALUE=NO; MODE=windows ;;
	global-on) FLAGS=4000; KEY=ClassicScreen; VALUE=YES; MODE=screen ;;
	global-off) FLAGS=none; KEY=ClassicScreen; VALUE=NO; MODE=windows ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS HOLD_PASSES=${HOLD_PASSES:-100} "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/CSCR1.result" "$WORK/windows.txt"
cd "$WORK"
# the settings of the case (any other setting of the domain stays, and can change the outcome)
settings() {
	if [ "$1" = set ]; then
		darling shell defaults write $DOMAIN ClassicScreenSize 640x480 > /dev/null 2>&1 || return 1
		[ -z "$KEY" ] || darling shell defaults write $DOMAIN "$KEY" -bool "$VALUE" > /dev/null 2>&1 || return 1
	else
		darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
		[ -z "$KEY" ] || darling shell defaults delete $DOMAIN "$KEY" > /dev/null 2>&1
	fi
	return 0
}
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
settings set || { echo "FAIL: cscreen1: the settings of the case cannot be written"; exit 1; }
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cscreen1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/CSCR1.result" ] && break; sleep 1; done
sleep 2
if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
	swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("pid") and n.get("name"): print(n["name"])
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))' > "$WORK/windows.txt"
elif [ -n "${DISPLAY:-}" ]; then
	ids=$(xprop -root _NET_CLIENT_LIST 2>/dev/null | sed -n 's/.*# //p' | tr -d ',')
	for id in $ids; do
		xprop -id "$id" _NET_WM_NAME 2>/dev/null | sed -n 's/^_NET_WM_NAME.* = "\(.*\)"$/\1/p'
	done > "$WORK/windows.txt"
fi
wait "$app" 2> /dev/null
settings clear
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/CSCR1.result" "$WORK/windows.txt" "$MODE" "${DARLING_APPKIT_BACKEND:-x11}"
