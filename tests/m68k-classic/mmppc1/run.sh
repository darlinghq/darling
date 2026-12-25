#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The 68k-to-PowerPC Mixed Mode test: a classic 68k application (mmppc1) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. It loads a PowerPC fragment from its own data fork with GetDiskFragment and calls its routines through descriptors
# it makes with NewRoutineDescriptor(kPowerPCISA), then writes a result record that this script checks. With 24 the program runs with 24-bit
# addressing, where a PowerPC fragment is refused with cfragArchitectureErr, and that is what is checked.
#
#   run.sh <scratch directory> [model] [24]    model is DARLING_M68K_MODEL (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [24]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" ${3:-} > /dev/null
rm -f "$WORK/MMPPC1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mmppc1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/MMPPC1.result" $rc ${3:-32}
