#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The system font test: a pure 68k application (sysfont1, see code1.s) with a SIZE resource without acceptSuspendResumeEvents (so the
# classic screen) is launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It draws
# its menu bar and asks QuickDraw about the system font; check_result.py checks that the titles of the menu bar in the screen's pixels
# are the glyphs of the bitmap system font of ClassicSystem.rsrc (SystemFont.r), pixel for pixel, and that family 0 is that font for
# the Font Manager (GetFontName, GetFNum, GetFontInfo, StringWidth, SysFontFam).
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
# the program reads the screen as 1 bit a pixel: a 1-bit screen is set for the run (Automatic gives a program with a SIZE
# resource 256 colours, classic_screen.h) and taken away at the end
darling shell defaults write org.darlinghq.classic ClassicScreenDepth -int 1 > /dev/null 2>&1 || { echo "FAIL: sysfont1: the setting cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenDepth > /dev/null 2>&1' EXIT
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SYSF1.m1"
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/sysfont1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SYSF1.m1" "$HERE/../../../src/frameworks/Carbon/Classic/resources/SystemFont.r" $rc
