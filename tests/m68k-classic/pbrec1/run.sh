#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The old-record test: a pure 68k application (pbrec1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It calls the old File Manager calls (PBOpen, PBGetFInfo, PBGetCatInfo, PBGetVol, PBCreate, PBDelete) with parameter blocks of their documented sizes,
# each followed by other data, and with Str31 name buffers, and writes a result record that check_result.py checks. Needs no window system beyond the classic screen the program has to itself (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/PBREC1.result"
cd "$WORK"
darling shell true > /dev/null 2>&1 || sleep 3
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/pbrec1" > "$WORK/run.log" 2>&1
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/PBREC1.result"
