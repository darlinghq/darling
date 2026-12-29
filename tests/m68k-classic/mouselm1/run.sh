#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The low-memory globals of the mouse (classic_mouse.h, GUESS LM1): the 68k fixture mouselm1 (code1.s) is launched by the classic launcher in the
# guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland) whose pointer rests during the run, on Wayland in the middle of the screen, where the display of the program is.
#
#   run.sh <scratch directory> [model]    model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SCRDEPTH1.result"
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mouselm1" > "$WORK/run.log" 2>&1 || true
python3 -B -I "$HERE/check_result.py" "$WORK/SCRDEPTH1.result"
