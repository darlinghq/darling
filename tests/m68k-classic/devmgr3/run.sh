#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The test of DriverInstall and DriverRemove: a pure 68k application of our own (devmgr3) is launched by the classic launcher in the
# guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It installs drivers of its own in the unit table, opens them by
# name, calls and closes them and removes them, and writes the results that check_result.py checks. Needs a window system (DISPLAY, or
# WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/DEVMGR3.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/devmgr3" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/DEVMGR3.result" $rc
