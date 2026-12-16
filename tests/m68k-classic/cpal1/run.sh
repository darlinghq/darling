#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Palette Manager test: a pure 68k application (cpal1) makes a palette with _NewPalette, sets and reads back the colour and the usage of
# an entry, and disposes of it. check_result.py checks the record. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/CPAL1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cpal1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/CPAL1.result" $rc "$WORK/run.log"
