#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The processor cache test: a pure 68k application (swmmu1) puts values into D2 and A2, calls _FlushCodeCache (the trap that a program calls after
# it has written code it is about to run) and checks that the call returns and leaves those registers alone. The result record is checked by
# check_result.py.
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
rm -f "$WORK/SWMMU1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/swmmu1" > "$WORK/run.log" 2>&1
rc=$?
set -e
# the application's own addressing mode: 32-bit when the SIZE flags have is32BitCompatible (0x0080), else 24-bit
EXPECT=$(( (0x${SIZE_FLAGS:-4000} & 0x80) != 0 ? 1 : 0 ))
python3 -B -I "$HERE/check_result.py" "$WORK/SWMMU1.result" $rc "$WORK/run.log" $EXPECT
