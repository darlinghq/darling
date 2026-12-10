#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The 24-bit heap test: a pure 68k application (mem24) whose SIZE resource lacks is32BitCompatible is launched by the classic launcher in
# the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It runs with 24-bit addressing: it sets and clears the flag bits
# in the high byte of a master pointer with BSET and BCLR, dereferences and passes pointers with flags, lets the Memory Manager purge a
# purgeable handle, and reads a resource through its handle; it writes a result record that this script checks.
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
rm -f "$WORK/MEM24.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mem24" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/MEM24.result" $rc
