#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Disk Driver test: attaches two floppy images of our own (disks.py) and launches a pure 68k application (floppy1) with the classic
# launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It reads the disks through '.Sony' and writes a result
# record for each call, which check_result.py checks. Needs no display. No other floppy image may be attached: the drives are counted from 1.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   SIZE_FLAGS      the SIZE flags in hex: 0080 (default, 32-bit addressing) or 4000 (24-bit addressing)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
python3 -B "$HERE/disks.py" "$WORK"
rm -f "$WORK/FLOPPY1.result"
cd "$WORK"
detach() { timeout 60 darling shell hdiutil detach -quiet "/Volumes/$1" > /dev/null 2>&1 || true; }
trap 'detach FLOPPY2; detach FLOPPY1' EXIT
timeout 60 darling shell hdiutil attach -quiet "/Volumes/SystemRoot$WORK/FLOPPY1.moof"
timeout 60 darling shell hdiutil attach -quiet "/Volumes/SystemRoot$WORK/FLOPPY2.moof"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/floppy1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B "$HERE/check_result.py" "$WORK/FLOPPY1.result" $rc
