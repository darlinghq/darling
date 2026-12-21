#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The TEDispatch test: a pure 68k application (tedisp1, a SIZE resource without the 32-bit flag, so a 24-bit application) is launched
# by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It calls the selectors of _TEDispatch
# for styles and hooks on a styled and on a plain TextEdit record (TEGetStyleHandle, TESetStyleHandle, TEGetStyleScrapHandle,
# TEUseStyleScrap, TENumStyles, TEStylePaste, TECustomHook, TEFeatureFlag) and writes a result record that this script checks. No display
# is needed.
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
rm -f "$WORK/TED1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/tedisp1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/TED1.result" $rc
