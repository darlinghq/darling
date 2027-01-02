#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window placement test: a pure 68k application (winplace1, a SIZE resource with acceptSuspendResumeEvents, so its window is a window of the window
# system) is launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. Its window is 360 points tall on
# a screen of 480 points and entirely on it; the last rows of it are black. drive.py looks at the window on the screen: wherever the window system
# placed it (a Wayland compositor decides), the black rows must show. Needs a window system (X11 with a window manager, xdotool and import, or a
# headless sway and grim) and PIL.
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
"$HERE/build.sh" "$WORK/app" > /dev/null
set +e
python3 -B -I "$HERE/drive.py" "$MODE" "$WORK/app" "$MODEL" > "$WORK/drive.log" 2>&1
python3 -B -I "$HERE/check_result.py" "$WORK/drive.log"
