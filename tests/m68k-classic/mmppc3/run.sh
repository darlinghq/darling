#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The PowerPC-to-68k Mixed Mode test: a classic 68k application (mmppc3) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. It loads a PowerPC fragment from its own data fork and calls PowerPC routines that read and write low memory, call
# a 68k routine of the program back with CallUniversalProc and make a descriptor of it with NewRoutineDescriptor(kM68kISA), then writes a result
# record that this script checks.
#
#   run.sh <scratch directory> [model]    model is DARLING_M68K_MODEL (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/MMPPC3.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mmppc3" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/MMPPC3.result" $rc
