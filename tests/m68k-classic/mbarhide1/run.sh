#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The menu bar test: a pure 68k application (mbarhide1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It hides the menu bar by writing 0 to MBarHeight and shows it again; check_result.py checks what FindWindow and MenuKey
# answered. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> <case> [model]   case is screen (the classic screen) or windows (the windows of the window system);
#                                               model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
case $CASE in
	screen) FLAGS=0080 ;;
	windows) FLAGS=4080 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
mkdir -p "$WORK"
SIZE_FLAGS=$FLAGS "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/MBARHIDE1.*
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/mbarhide1" > "$WORK/run.log" 2>&1
python3 -B -I "$HERE/check_result.py" "$WORK/MBARHIDE1.result" "$CASE"
