#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The offscreen world test: a pure 68k application (gworld1) is launched by the classic launcher in the guest of an installed Darling that has
# ppc in DARLING_EMU_GUESTS. It calls the selector-dispatched QDExtensions trap (NewGWorld, GetGWorld, SetGWorld, LockPixels, ...) and
# draws into the world; it writes a result record that this script checks. Needs a display (DISPLAY or the Wayland variables).
#
#   run.sh <scratch directory> [model] [24]    model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040; 24 forces 24-bit addressing
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [24]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" ${3:-} > /dev/null
rm -f "$WORK/GWORLD1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/gworld1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/GWORLD1.result" $rc
