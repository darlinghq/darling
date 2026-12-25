#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Font Manager calls SetFScaleDisable and SetFractEnable: a pure 68k application (fontfl1) calls them and reads the low-memory flag bytes back (FScaleDisable 0xA63,
# FractEnable 0xBF4), writes what it found; check_result.py checks the record.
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
rm -f "$WORK/FONTFL1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/fontfl1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/FONTFL1.result" $rc "$WORK/run.log"
