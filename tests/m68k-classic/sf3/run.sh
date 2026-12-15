#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The CustomGetFile test: a pure 68k application (sf3) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It calls CustomGetFile at the point (-1,-1) with a dialog hook that records
# what the reply it is given says. drive.py is the user of the dialog (a screenshot, then the Down arrow selects the folder AAfolder, then Escape);
# check_result.py checks the record. Needs a window system (X11 with a window manager and xdotool, or a headless sway and wtype: see drive.py).
#
#   run.sh <scratch directory> [model] [x11|wayland]       model is DARLING_M68K_MODEL: 68000 (24-bit addressing), 68030 (default), ...
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [x11|wayland]}")
MODEL=${2:-68030}
MODE=${3:-x11}
mkdir -p "$WORK/app/AAfolder"
"$HERE/build.sh" "$WORK/app" > /dev/null
set +e
python3 -B -I "$HERE/drive.py" "$MODE" "$WORK/app" "$MODEL" > "$WORK/drive.log" 2>&1
python3 -B -I "$HERE/check_result.py" "$WORK/app/SF3.result" 0
