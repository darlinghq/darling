#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The classic screen's own-desk test: a pure 68k application (cscreen5, see code1.s) with a SIZE resource without
# acceptSuspendResumeEvents (so the classic screen) is launched by the classic launcher in the guest of an installed Darling that has
# ppc in DARLING_EMU_GUESTS. It makes a document window and, behind it, a document window as large as the screen, in whose port it paints
# its own desk pattern and a palette; check_result.py checks them in the screen's pixels. Case screen24: a 24-bit application; case
# screen32: 32-bit compatible.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> screen24|screen32 [model]   model is DARLING_M68K_MODEL: 68000 (default) ... 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
case $CASE in
	screen24) FLAGS=0000 ;;
	screen32) FLAGS=0080 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/CSCR5.m1
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# the screen is pinned to 512x342: its SIZE resource makes Automatic give a 68k program 640x480 (classic_screen.h, GUESS S2)
darling shell defaults write org.darlinghq.classic ClassicScreenSize -string 512x342 > /dev/null 2>&1 || { echo "FAIL: cscreen5: the screen size cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenSize > /dev/null 2>&1' EXIT
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cscreen5" > "$WORK/run.log" 2>&1
set -e
python3 -B -I "$HERE/check_result.py" "$WORK" "$CASE"
