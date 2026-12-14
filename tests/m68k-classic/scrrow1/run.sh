#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The screen row test: a pure 68k application (scrrow1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS, on a 640 by 480 classic screen. It sets the main device to 4 and to 8 bits and reads the low-memory globals ScrnBase and ScreenRow
# and the device's pixel map after each; check_result.py checks that the globals describe the main screen. A window system is needed (DISPLAY, or
# WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SCRROW1.result"
cd "$WORK"
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: scrrow1: the setting cannot be written"; exit 1; }
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/scrrow1" > "$WORK/run.log" 2>&1
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SCRROW1.result"
