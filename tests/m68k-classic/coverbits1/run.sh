#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The test of CopyBits into the portBits of a window: a pure 68k application (coverbits1) copies BitMaps of its own into the window's
# portBits, the bit map of the screen, with the port of the window and with a port of its own as the current one, also where another
# window covers the window and above the window, and writes a result record that check_result.py checks. Needs a window system (DISPLAY,
# or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040
#   ADDRESSING      24 or 32: DARLING_M68K_ADDRESSING for the run (default: the application's own, 24-bit)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
# the program reads the screen as 1 bit a pixel: a 1-bit screen is set for the run (Automatic gives a program with a SIZE
# resource 256 colours, classic_screen.h) and taken away at the end
darling shell defaults write org.darlinghq.classic ClassicScreenDepth -int 1 > /dev/null 2>&1 || { echo "FAIL: coverbits1: the setting cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenDepth > /dev/null 2>&1' EXIT
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/COVERBIT.result"
cd "$WORK"
set +e
env ${ADDRESSING:+DARLING_M68K_ADDRESSING=$ADDRESSING} DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/coverbits1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/COVERBIT.result" $rc
