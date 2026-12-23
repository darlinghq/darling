#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The moved color port test: a pure 68k application (cportmove1) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS. It moves a color port it opened in its own storage and copies bits into it; it writes a result
# record that this script checks. Needs a display (DISPLAY or the Wayland variables).
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/CPORTMOVE1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cportmove1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/CPORTMOVE1.result" $rc $MODEL
