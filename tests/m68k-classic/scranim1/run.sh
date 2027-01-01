#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The palette animation test: a pure 68k application (scranim1, see code1.s) of 256 colors on a 640x480 screen (the settings ClassicScreenSize
# and ClassicScreenDepth, which this script writes) writes pixels of an animated entry into the main device's memory and through its window's
# pixel map, and changes the entry's color with AnimatePalette twice; this script photographs the host's screen each time (import on X11, grim
# on Wayland). check_result.py checks the calls (Palette2CTab's resizing, the device's table), check_shots.py the colors shown.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [classic|windows] [model]
#     classic (default): the program has the classic screen (no acceptSuspendResumeEvents); all three blocks are on the screen
#     windows: its window is a window of the window system; only the block inside the window can be seen
#     model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [classic|windows] [model]}")
MODE=${2:-classic}
MODEL=${3:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
case $MODE in classic) FLAGS=0080 ;; windows) FLAGS=4080 ;; *) echo "run.sh: mode $MODE is neither classic nor windows" >&2; exit 2 ;; esac
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/SCRANIM1.* "$WORK"/p?.png
cd "$WORK"
shoot() {
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then grim "$1"; else import -window root "$1"; fi
}
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: scranim1: the setting cannot be written"; exit 1; }
darling shell defaults write $DOMAIN ClassicScreenDepth -int 8 > /dev/null 2>&1 || { echo "FAIL: scranim1: the setting cannot be written"; exit 1; }
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/scranim1" > "$WORK/run.log" 2>&1 &
app=$!
for n in 1 2; do
	for i in $(seq 120); do [ -e "$WORK/SCRANIM1.p$n" ] && break; sleep 0.5; done
	sleep 1.5
	shoot "$WORK/p$n.png" 2> /dev/null
	: > "$WORK/SCRANIM1.g$n"
done
wait "$app" 2> /dev/null
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
darling shell defaults delete $DOMAIN ClassicScreenDepth > /dev/null 2>&1
set -e
rc=0
python3 -B -I "$HERE/check_result.py" "$WORK/SCRANIM1.result" || rc=1
python3 -B -I "$HERE/check_shots.py" "$WORK" "$MODE" || rc=1
exit $rc
