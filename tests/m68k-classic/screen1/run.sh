#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The 1-bit screen test: a pure 68k application (screen1) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS. It reads qd.screenBits and the low-memory globals ScrnBase and ScreenRow, writes a block
# straight into the screen's bits, draws into a BitMap of its own through OpenPort and SetPortBits, copies it to the screen with
# CopyBits, and writes a result record that this script checks. With a display, the screen is photographed while the application waits
# for events (screenshot.py), on X11 or on Wayland.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040 (the 68000 and
#                                               68010 run 24-bit: the screen is in memory below 16 MiB)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   SCREEN1_SHOT    x11 or wayland: also photograph the screen (DISPLAY, or XDG_RUNTIME_DIR and WAYLAND_DISPLAY, name the session)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
HOLD=0
[ -n "$SCREEN1_SHOT" ] && HOLD=300
mkdir -p "$WORK"
# the program reads the screen as 1 bit a pixel: a 1-bit screen is set for the run (Automatic gives a program with a SIZE
# resource 256 colours, classic_screen.h) and taken away at the end
darling shell defaults write org.darlinghq.classic ClassicScreenDepth -int 1 > /dev/null 2>&1 || { echo "FAIL: screen1: the setting cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenDepth > /dev/null 2>&1' EXIT
HOLD_PASSES=$HOLD "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SCRN1.result"
cd "$WORK"
if [ -n "$SCREEN1_SHOT" ]; then
	( for i in $(seq 100); do [ -s "$WORK/SCRN1.result" ] && break; sleep 0.5; done; sleep 2
	  python3 -B -I "$HERE/screenshot.py" "$SCREEN1_SHOT" "$WORK/shot.png" > "$WORK/shot.log" 2>&1 ) &
	SHOT=$!
fi
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/screen1" > "$WORK/run.log" 2>&1
rc=$?
[ -n "$SHOT" ] && wait $SHOT
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SCRN1.result" $rc "$WORK/shot.log" ${SCREEN1_SHOT:+shot}
