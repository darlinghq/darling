#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The huge window test: a pure 68k application (hugewin1, see code1.s; a SIZE resource with acceptSuspendResumeEvents, so its window is a window of
# the window system) makes a plain window of -8000, -8000, 8000, 8000, draws nothing in it and writes a black bar straight into the screen's memory.
# It is launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS; drive.py photographs the
# host's screen and looks for the bar, check_result.py checks that the window kept its classic size.
# Needs a window system (X11 with a window manager and import, or a headless sway and grim) and PIL.
#
#   run.sh <scratch directory> [model] [x11|wayland]       model is DARLING_M68K_MODEL: 68000, 68030 (default), ...
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [x11|wayland]}")
MODEL=${2:-68030}
MODE=${3:-x11}
mkdir -p "$WORK/app"
HOLD_TICKS=${HOLD_TICKS:-1200} "$HERE/build.sh" "$WORK/app" > /dev/null
set +e
python3 -B -I "$HERE/drive.py" "$MODE" "$WORK/app" "$MODEL" > "$WORK/drive.log" 2>&1
python3 -B -I "$HERE/check_result.py" "$WORK/app/HWN1.result" "$WORK/drive.log"
