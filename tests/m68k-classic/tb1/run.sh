#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Toolbox test: a pure 68k application (tb1, a SIZE resource without the 32-bit flag, so a 24-bit application) is launched by the
# classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It calls SetGrowZone, UnpackBits with pointer
# variables that keep flag bits in their high bytes, NewWindow with storage of its own (read back: the result, portRect, the update
# event's message), InvalRect and ValidRect on the current port, and makes a second window behind all the others (FrontWindow is still
# the first). It writes a result record that check_result.py checks. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040 (the application is
#                                           24-bit whatever the model)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/TB1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/tb1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/TB1.result" $rc
