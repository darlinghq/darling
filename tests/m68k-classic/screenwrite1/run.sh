#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The screen writes test: a pure 68k application (screenwrite1, a SIZE resource with acceptSuspendResumeEvents, so its window is a window of the window system)
# is launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It writes a black bar straight into the
# screen's memory over its window and later draws in the window with QuickDraw; drive.py looks at the window on the screen after each (the bar must show over
# the window, and QuickDraw's drawing must replace it). Needs a window system (X11 with a window manager, xdotool and import, or a headless sway and grim) and PIL.
#
#   run.sh <scratch directory> [model] [x11|wayland]       model is DARLING_M68K_MODEL: 68000 (24-bit addressing), 68030 (default), ...
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [x11|wayland]}")
MODEL=${2:-68030}
MODE=${3:-x11}
mkdir -p "$WORK/app"
# the program reads the screen as 1 bit a pixel: a 1-bit screen is set for the run (Automatic gives a program with a SIZE
# resource 256 colours, classic_screen.h) and taken away at the end
darling shell defaults write org.darlinghq.classic ClassicScreenDepth -int 1 > /dev/null 2>&1 || { echo "FAIL: screenwrite1: the setting cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenDepth > /dev/null 2>&1' EXIT
"$HERE/build.sh" "$WORK/app" > /dev/null
set +e
python3 -B -I "$HERE/drive.py" "$MODE" "$WORK/app" "$MODEL" > "$WORK/drive.log" 2>&1
python3 -B -I "$HERE/check_result.py" "$WORK/drive.log"
