#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# Width tables of fonts asked for by turns: a pure 68k application (widthcache1) asks FMSwapFont for two fonts by turns, 120 times, and checks
# that the global width table is the one of each request; check_result.py also wants the 120 calls to take less than a second (a classic Mac
# makes them in a fraction of that), and the table's widths to be CharWidth's.
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/WIDTHCACHE1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 300 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/widthcache1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/WIDTHCACHE1.result" $rc "$WORK/run.log" $MODEL
