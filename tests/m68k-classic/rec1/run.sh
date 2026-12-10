#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The record-handle test: a pure 68k application (rec1, a SIZE resource without the 32-bit flag, so a 24-bit application) is launched
# by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It records a picture (OpenPicture,
# PaintRect, ClosePicture) and makes a TextEdit record (TENew, TESetText), sets the lock bit in the high byte of the master pointers of
# the PicHandle and the TEHandle with BSET (as 24-bit applications lock a handle), reads the records through the handles (picSize and
# picFrame; teLength and the text handle), calls DrawPicture, TEGetText, KillPicture and TEDispose with the bit set, and writes a result
# record that this script checks. No display is needed.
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
rm -f "$WORK/REC1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/rec1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/REC1.result" $rc
