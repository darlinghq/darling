#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The CopyBits test: a pure 68k application (copybits1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It makes a color window and offscreen worlds of 8, 16 and 32 bits a pixel, copies each to the window with CopyBits and reads pixels of the window, and writes a result record that this script checks. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   SCREEN_DEPTH    the depth the program sets the main screen to: 8 (default), 16 or 32
#   SIZE_FLAGS      the SIZE flags in hex: 0080 (default, 32-bit addressing) or 4000 (24-bit addressing)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
PICT=${USE_PICT:-1}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
USE_PICT=$PICT "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/COPYBITS1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/copybits1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/COPYBITS1.result" $rc "$PICT"
