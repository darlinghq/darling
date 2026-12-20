#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The segment-loading test: a pure 68k application (lseg3) with 24-bit addressing and a 512 KB partition is launched by the classic launcher
# in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It first gets the CODE resources of six segments of 40000 bytes with
# GetResource, then calls one routine in each, so that _LoadSeg runs each segment from the handle the program holds. With a partition of 400000
# bytes that only works if no segment is in memory twice (Inside Macintosh: Processes, Segment Manager: the loader locks the segment's CODE
# resource, it does not copy it); the result record is checked by check_result.py. No display is needed.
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
rm -f "$WORK/LSG3.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/lseg3" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/LSG3.result" $rc "$WORK/run.log"
