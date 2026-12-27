#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The port pixel value test: a pure 68k application (pmindex1) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS, on classic screens of 4 and 8 bits a pixel. It reads the pixel values of palette entries from its window
# port's fgColor, draws an offscreen image with them and copies it to the window; check_result.py checks what it recorded. Needs a window
# system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/PMINDEX1.*
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: pmindex1: the setting cannot be written"; exit 1; }
set +e
rc=0
for depth in 4 8; do
	rm -f PMINDEX1.result
	darling shell defaults write $DOMAIN ClassicScreenDepth -int $depth > /dev/null 2>&1 || { echo "FAIL: pmindex1: the setting cannot be written"; exit 1; }
	DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/pmindex1" > "$WORK/run$depth.log" 2>&1
	python3 -B -I "$HERE/check_result.py" "$WORK/PMINDEX1.result" $depth || rc=1
done
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
darling shell defaults delete $DOMAIN ClassicScreenDepth > /dev/null 2>&1
exit $rc
