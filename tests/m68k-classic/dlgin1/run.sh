#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The dialog input test: a pure 68k application (dlgin1, a SIZE resource without acceptSuspendResumeEvents, so it has the classic screen to itself) is
# launched by the classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It makes a modal dialog and runs ModalDialog
# twice; drive.py plays the user (types "abc", clicks OK, clicks Cancel) and check_result.py checks what the application saw. Needs a window system
# (X11 with a window manager and xdotool, or a headless sway and wtype: see drive.py).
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
python3 -B -I "$HERE/check_result.py" "$WORK/app/DGI1.result"
