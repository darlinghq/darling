#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The segment-placement test: a pure 68k application (seghigh1) with 24-bit addressing makes a nonrelocatable block, calls a routine in a
# segment whose resource is not resLocked, then grows the block with SetPtrSize. _LoadSeg moves such a segment toward the top of the heap
# before locking it (Inside Macintosh: Processes, Segment Manager, "Loading Code Segments"), so the locked segment does not sit right above
# the block and the block can grow. check_result.py checks the result record. No display is needed.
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
rm -f "$WORK/SEGHI1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/seghigh1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SEGHI1.result" $rc "$WORK/run.log"
