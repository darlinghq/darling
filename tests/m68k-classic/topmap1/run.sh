#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The application's resource file through the File Manager and TopMapHndl (GUESS.tsv RM5): a pure 68k application (topmap1) reads its resource header
# with _Read on CurApRefNum, asks _GetEOF, moves the mark with _SetFPos and reads at the mark, and follows TopMapHndl to the resource map. The result
# record is checked by check_result.py: the reads give the file's bytes, and the map is the file's map with CurApRefNum in it.
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   SIZE_FLAGS      the SIZE flags word in hex (default 4000, 24-bit addressing; 4080 for 32-bit)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/TOPMAP1.result" "$WORK"/TOPMAP1.{second,third,fourth,fifth}
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/topmap1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/TOPMAP1.result" $rc "$WORK/run.log"
