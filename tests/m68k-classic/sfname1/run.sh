#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Standard File long name test: a pure 68k application (sfname1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It shows SFPGetFile's dialog in a folder whose name is wider than the box for it and counts the black pixels inside and to the right of
# the box. Needs a window system, the one of the environment of the caller.
#
#   run.sh <scratch directory> [model]       model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
command -v "${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin/m68k-elf-as" > /dev/null || { echo "SKIP: no m68k-elf binutils"; exit 77; }
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
mkdir -p "$WORK/WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"
rm -f "$WORK"/SFNAME1.result
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/sfname1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SFNAME1.result" $rc
