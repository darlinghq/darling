#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The screen depth test: a pure 68k application (depth24, see code1.s) with a SIZE resource without acceptSuspendResumeEvents (so the classic
# screen, 640x480 by the setting ClassicScreenSize that this script writes) is launched by the classic launcher in the guest of an installed
# Darling that has ppc in DARLING_EMU_GUESTS. It asks for the depths 4 and 2 (HasDepth, SetDepth through PaletteDispatch), reads the main device's
# pixel map and color table, writes color indexes straight into the main device's memory, paints a window with QuickDraw and recolors a hardware
# table entry; this script photographs the host's screen after each of its three phases (import on X11, grim on Wayland) and check_shots.py
# checks the colors, check_result.py the results of the calls and the device.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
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
rm -f "$WORK"/DEPTH24.* "$WORK"/p?.png
cd "$WORK"
shoot() {
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then grim "$1"; else import -window root "$1"; fi
}
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: depth24: the setting cannot be written"; exit 1; }
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/depth24" > "$WORK/run.log" 2>&1 &
app=$!
for n in 1 2 3; do
	for i in $(seq 120); do [ -e "$WORK/DEPTH24.p$n" ] && break; sleep 0.5; done
	# a second after the program put the phase on the screen (it goes through its event loop meanwhile), then it may go on
	sleep 1.5
	shoot "$WORK/p$n.png" 2> /dev/null
	: > "$WORK/DEPTH24.g$n"
done
wait "$app" 2> /dev/null
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
set -e
rc=0
python3 -B -I "$HERE/check_result.py" "$WORK/DEPTH24.result" 640 480 || rc=1
python3 -B -I "$HERE/check_shots.py" "$WORK" || rc=1
exit $rc
