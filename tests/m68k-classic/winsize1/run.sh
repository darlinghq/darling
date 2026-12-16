#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The windowed screen size test: a pure 68k application (winsize1, bundle signature WSZ1, a SIZE resource with acceptSuspendResumeEvents, so its
# windows are windows of the window system) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS, with the user's settings of the case, and check_result.py checks the size of the main screen that it saw (qd.screenBits, the
# main device's gdRect and pixel map, ScreenRow, ScrnBase) and where the window it made relative to the screen's bounds is on the host display
# (classic_screen.h):
#   default     no setting                                           640x480
#   size800     ClassicScreenSize 800x600                            800x600
#   display     ClassicScreenSize display                            the size of the host display
#   creator     ClassicScreenSize.WSZ1 1024x768                      1024x768
#   precedence  ClassicScreenSize 800x600, ClassicScreenSize.WSZ1 1024x768     1024x768 (the application's setting first)
#   other       ClassicScreenSize.OTHR 1024x768                      640x480 (the setting of another application does not count)
# The test takes its settings away at the end. The window must be a window of the window system in the size it was made, and on X11 at the
# place of the screen on the host display (centred) plus its place in the screen. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland and swaymsg, in the environment).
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
SETTINGS=()
case $CASE in
	default) EXPECT=640x480 ;;
	size800) SETTINGS=(ClassicScreenSize 800x600) EXPECT=800x600 ;;
	display) SETTINGS=(ClassicScreenSize display) EXPECT=host ;;
	creator) SETTINGS=(ClassicScreenSize.WSZ1 1024x768) EXPECT=1024x768 ;;
	precedence) SETTINGS=(ClassicScreenSize 800x600 ClassicScreenSize.WSZ1 1024x768) EXPECT=1024x768 ;;
	other) SETTINGS=(ClassicScreenSize.OTHR 1024x768) EXPECT=640x480 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
mkdir -p "$WORK"
HOLD_PASSES=${HOLD_PASSES:-100} "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/WSZ1.result" "$WORK/windows.txt"
cd "$WORK"
settings() {
	local i
	for ((i = 0; i < ${#SETTINGS[@]}; i += 2)); do
		if [ "$1" = set ]; then
			darling shell defaults write $DOMAIN "${SETTINGS[i]}" -string "${SETTINGS[i+1]}" > /dev/null 2>&1 || return 1
		else
			darling shell defaults delete $DOMAIN "${SETTINGS[i]}" > /dev/null 2>&1
		fi
	done
	return 0
}
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
settings set || { echo "FAIL: winsize1: the settings of the case cannot be written"; exit 1; }
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/winsize1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/WSZ1.result" ] && break; sleep 1; done
sleep 2
HOST=
if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then
	swaymsg -t get_tree 2> /dev/null | python3 -I -c '
import json, sys
def walk(n):
    if n.get("pid") and n.get("name"): print("%s\t%dx%d\t-\t-" % (n["name"], n["window_rect"]["width"], n["window_rect"]["height"]))
    for k in ("nodes", "floating_nodes"):
        for c in n.get(k, []): walk(c)
walk(json.load(sys.stdin))' > "$WORK/windows.txt"
	HOST=$(swaymsg -t get_outputs -r 2> /dev/null | python3 -I -c '
import json, sys
m = json.load(sys.stdin)[0]["current_mode"]
print("%dx%d" % (m["width"], m["height"]))')
elif [ -n "${DISPLAY:-}" ]; then
	ids=$(xprop -root _NET_CLIENT_LIST 2>/dev/null | sed -n 's/.*# //p' | tr -d ',')
	for id in $ids; do
		name=$(xprop -id "$id" _NET_WM_NAME 2>/dev/null | sed -n 's/^_NET_WM_NAME.* = "\(.*\)"$/\1/p')
		info=$(xwininfo -id "$id" 2>/dev/null | awk '/Absolute upper-left X:/ {x=$4} /Absolute upper-left Y:/ {y=$4} /Width:/ {w=$2} /Height:/ {h=$2} END {print w "x" h "\t" x "\t" y}')
		printf '%s\t%s\n' "$name" "$info"
	done > "$WORK/windows.txt"
	HOST=$(xwininfo -root 2>/dev/null | awk '/Width:/ {w=$2} /Height:/ {h=$2} END {print w "x" h}')
fi
wait "$app" 2> /dev/null
settings clear
set -e
[ "$EXPECT" = host ] && EXPECT=$HOST
python3 -B -I "$HERE/check_result.py" "$WORK/WSZ1.result" "$WORK/windows.txt" "${DARLING_APPKIT_BACKEND:-x11}" "$EXPECT" "$HOST"
