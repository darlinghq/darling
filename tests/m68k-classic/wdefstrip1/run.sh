#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The menu strip test: a pure 68k application (wdefstrip1) is launched by the classic launcher in the guest of an installed Darling that has
# ppc in DARLING_EMU_GUESTS, with windows of the window system and the menu bar in its windows. It records the height of the frame above
# the content of a document window and of a window of its own definition; check_result.py checks that only the document window carries the
# menu bar. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment) without a global
# menu.
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 (24-bit addressing), 68030 (default), 68040
#   SIZE_FLAGS      see build.sh (4080: a 32-bit application)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/WDSTRIP1.*
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/wdefstrip1" > "$WORK/run.log" 2>&1
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/WDSTRIP1.result"
