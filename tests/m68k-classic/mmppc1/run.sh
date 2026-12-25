#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The 68k-to-PowerPC Mixed Mode test: a classic 68k application (mmppc1) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. It loads a PowerPC fragment from its own data fork with GetDiskFragment and calls its routines through descriptors
# it makes with NewRoutineDescriptor(kPowerPCISA), then writes a result record that this script checks. With 24 the program runs with 24-bit
# addressing and loads its fragment from another file (mmppc1.lib), where a PowerPC fragment is refused with cfragArchitectureErr, and that is what
# is checked. With ppcfile its SIZE resource lacks is32BitCompatible too, but its own data fork carries the PowerPC container, so it runs with
# 32-bit addressing (GUESS A2) and must pass as with 32.
#
#   run.sh <scratch directory> [model] [24|ppcfile]    model is DARLING_M68K_MODEL (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [24|ppcfile]}")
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
