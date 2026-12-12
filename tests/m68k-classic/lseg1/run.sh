#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The segment-loading test: a pure 68k application (lseg1) with 24-bit addressing and a 512 KB partition is launched by the classic launcher
# in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It opens a window of 2000 by 1500 pixels, then calls one routine
# in each of six more code segments of 30000 bytes, so that _LoadSeg has to find room for all of them, and writes what it saw to a result
# record that check_result.py checks. The window's pixels are the system's memory (on a Mac a window is drawn in the screen), so they must not
# use up the partition that the segments are loaded into. No display is needed.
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
rm -f "$WORK/LSG1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/lseg1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/LSG1.result" $rc "$WORK/run.log"
