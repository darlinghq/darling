#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The new-port test: a pure 68k application (openport1, a SIZE resource without acceptSuspendResumeEvents, so it has the classic screen to itself, at
# scale 1 and 640 by 480 by the settings this script writes) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It makes a port with OpenPort and one with OpenCPort and paints a rectangle with each; the host photographs the screen (import on
# X11, grim on Wayland) and check_shots.py looks for the rectangles, check_result.py checks the ports' portBits, pixel map and portRect against the
# screen's. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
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
rm -f "$WORK"/OPENPORT1.* "$WORK"/p1.png
cd "$WORK"
shoot() {
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then grim "$1"; else import -window root "$1"; fi
}
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: openport1: the setting cannot be written"; exit 1; }
darling shell defaults write $DOMAIN ClassicScreenScale -int 1 > /dev/null 2>&1 || { echo "FAIL: openport1: the setting cannot be written"; exit 1; }
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/openport1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 120); do [ -e "$WORK/OPENPORT1.p1" ] && break; sleep 0.5; done
# a second after the program painted (it goes through its event loop meanwhile), then it may go on
sleep 1.5
shoot "$WORK/p1.png" 2> /dev/null
: > "$WORK/OPENPORT1.g1"
wait "$app" 2> /dev/null
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
darling shell defaults delete $DOMAIN ClassicScreenScale > /dev/null 2>&1
set -e
rc=0
python3 -B -I "$HERE/check_result.py" "$WORK/OPENPORT1.result" || rc=1
python3 -B -I "$HERE/check_shots.py" "$WORK" || rc=1
exit $rc
