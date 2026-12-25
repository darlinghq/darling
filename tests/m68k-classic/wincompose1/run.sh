#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window composition test: a pure 68k application (wincompose1) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS, with windows of the window system on a 640 x 480 screen. It draws in its windows and reads the screen's
# memory back; check_result.py checks what it found. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland,
# in the environment).
#
#   run.sh <scratch directory> [model] [depth]   model is DARLING_M68K_MODEL: 68000 (24-bit addressing), 68030 (default), 68040; depth is
#                                                ClassicScreenDepth (default: the automatic one)
#   SIZE_FLAGS      see build.sh (4080: a 32-bit application)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [depth]}")
MODEL=${2:-68030}
DEPTH=${3:-}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/WINCOMP1.*
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: wincompose1: the setting cannot be written"; exit 1; }
[ -n "$DEPTH" ] && darling shell defaults write $DOMAIN ClassicScreenDepth -int "$DEPTH" > /dev/null 2>&1
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/wincompose1" > "$WORK/run.log" 2>&1
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
[ -n "$DEPTH" ] && darling shell defaults delete $DOMAIN ClassicScreenDepth > /dev/null 2>&1
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/WINCOMP1.result"
