#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The picture test: a pure 68k application (rgncl1) gets a picture resource (a frame) from its resource file, draws it into its window and reads a pixel of the frame,
# with 32-bit and with 24-bit addressing (DARLING_M68K_ADDRESSING): the handle of the picture is one of the application's zone, and QuickDraw works on it.
# The result record is checked by check_result.py.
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
cd "$WORK"
status=0
for BITS in 32 24; do
	rm -f "$WORK/RGNCL1.result"
	set +e
	DARLING_M68K_ADDRESSING=$BITS DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/rgncl1" > "$WORK/run.log" 2>&1
	rc=$?
	set -e
	python3 -B -I "$HERE/check_result.py" "$WORK/RGNCL1.result" $rc "$WORK/run.log" $BITS || status=1
done
exit $status
