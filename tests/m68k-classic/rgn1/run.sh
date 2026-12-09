#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The region-handle test: a pure 68k application (rgn1, a SIZE resource without the 32-bit flag, so a 24-bit application) is launched
# by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It makes a region, sets and clears
# the lock bit in the high byte of the handle's master pointer with BSET and BCLR (as 24-bit applications lock a handle), calls RectRgn,
# PaintRgn (into a BitMap of its own) and OffsetRgn with the bit set or clear, reads the region's header through the handle, and writes
# a result record that this script checks. No display is needed.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/RGN1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/rgn1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/RGN1.result" $rc
