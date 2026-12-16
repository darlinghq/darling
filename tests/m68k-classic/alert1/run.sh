#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The alert test for a 68k program: a pure 68k application (alert1) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS. It starts the Toolbox and shows StopAlert(128) from ALRT and DITL resources (alert1.r). check_alert.py
# looks at the alert on the screen (the pixels of its text and of the default button's outline and label), presses Return and checks the item.
# Needs a window system: X11 with a window manager and xdotool, or a headless sway (see sf1/drive.py).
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
"$HERE/build.sh" "$WORK/app" > /dev/null
python3 -B -I "$HERE/check_alert.py" "$MODE" "$WORK/app" alert1 ALR1.result "$MODEL"
