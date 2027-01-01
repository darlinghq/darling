#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The master pointer test: a pure 68k application with 24-bit addressing (mplock1) locks a handle by writing its master pointer (BSET; stores in a
# loop, which the JIT compiles; _BlockMove; in a second block of master pointers), compacts the zone and checks that the block stayed, then
# clears the bit and checks that it moved. The result record is checked by check_result.py. DARLING_M68K_JIT (0, 1, eager) is passed on.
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
rm -f "$WORK/MPL1.result"
cd "$WORK"
set +e
timeout 180 darling shell env DARLING_M68K_MODEL=$MODEL DARLING_M68K_JIT=${DARLING_M68K_JIT:-1} "$LAUNCH" "/Volumes/SystemRoot$WORK/mplock1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/MPL1.result" $rc "$WORK/run.log"
