#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window storage test with flag bits in the baseAddr of the BitMap (24-bit addressing only): a pure 68k application (portbits7, a SIZE resource without the 32-bit flag, so a 24-bit application, unless ADDRESSING is 32)
# is launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It makes a window in storage of its own,
# stores a BitMap into the portBits of that record, paints a rectangle there, stores the window's portBits back, paints another, and writes a result
# record that check_result.py checks. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model] [mode]   model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040; mode is screen
#                                               (default, the classic screen) or windows (SIZE acceptSuspendResumeEvents)
#   ADDRESSING      24 or 32: DARLING_M68K_ADDRESSING for the run (default: the application's own, 24-bit)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
[ "${ADDRESSING:-24}" = 24 ] || { echo "PASS: portbits7 (skipped: the flag bits of an address are a 24-bit addressing matter)"; exit 0; }
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [mode]}")
MODEL=${2:-68000}
MODE=${3:-screen}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
# the program reads the screen as 1 bit a pixel: a 1-bit screen is set for the run (Automatic gives a program with a SIZE
# resource 256 colours, classic_screen.h) and taken away at the end
darling shell defaults write org.darlinghq.classic ClassicScreenDepth -int 1 > /dev/null 2>&1 || { echo "FAIL: portbits7: the setting cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenDepth > /dev/null 2>&1' EXIT
[ "$MODE" = windows ] && FLAGS=4000 || FLAGS=0000
SIZE_FLAGS=$FLAGS "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/PORTBITS7.result"
cd "$WORK"
set +e
env ${ADDRESSING:+DARLING_M68K_ADDRESSING=$ADDRESSING} DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/portbits7" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/PORTBITS7.result" $rc "${ADDRESSING:-24}"
