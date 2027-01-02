#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The video driver test: a pure 68k application (vdrv1, see code1.s) with a SIZE resource without acceptSuspendResumeEvents (so the
# classic screen, 640x480 by the setting ClassicScreenSize that this script writes) is launched by the classic launcher in the guest of an
# installed Darling that has ppc in DARLING_EMU_GUESTS. It talks to the driver of the main screen (PBStatus and PBControl on gdRefNum),
# writes color indexes straight into the main device's memory and recolors and fades them; this script photographs the host's screen after each
# of its four phases (import on X11, grim on Wayland) and check_shots.py checks the colors, check_result.py the results of the calls and the
# size that the main device has.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
# With the argument "windowed" the program is built to share the screen (SIZE with acceptSuspendResumeEvents) and makes a document window over
# the blocks, and no setting is written: its main screen is 640x480 by default, and the window system shows its window, with the pixels of its
# port, in the colors of the hardware table (the host may show the screen's memory in a surface of its own too). Only the window's part of
# each screenshot is checked in both cases, so that the host's background colour does not count (windowrect.py: xdotool or swaymsg).
#   run.sh <scratch directory> [model] [classic|windowed]   model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [classic|windowed]}")
MODEL=${2:-68030}
CASE=${3:-classic}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
mkdir -p "$WORK"
if [ "$CASE" = windowed ]; then WINDOWED=1 "$HERE/build.sh" "$WORK" > /dev/null; else "$HERE/build.sh" "$WORK" > /dev/null; fi
rm -f "$WORK"/VDRV1.* "$WORK"/p?.png "$WORK"/window.txt
cd "$WORK"
shoot() {
	if [ "${DARLING_APPKIT_BACKEND:-}" = wayland ]; then grim "$1"; else import -window root "$1"; fi
}
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
if [ "$CASE" != windowed ]; then
	darling shell defaults write $DOMAIN ClassicScreenSize -string 640x480 > /dev/null 2>&1 || { echo "FAIL: vdrv1: the setting cannot be written"; exit 1; }
fi
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/vdrv1" > "$WORK/run.log" 2>&1 &
app=$!
# the program's window: the classic screen's, or in the windowed case its document window. Only that part of the host's screen counts.
TITLE=vdrv1
[ "$CASE" = windowed ] && TITLE=vdrv1win
for n in 1 2 3 4; do
	for i in $(seq 120); do [ -e "$WORK/VDRV1.p$n" ] && break; sleep 0.5; done
	# a second after the program put the phase on the screen (it goes through its event loop meanwhile), then it may go on
	sleep 1
	shoot "$WORK/p$n.png" 2> /dev/null
	python3 -B -I "$HERE/windowrect.py" "${DARLING_APPKIT_BACKEND:-x11}" "$TITLE" > "$WORK/window.txt" 2> /dev/null
	: > "$WORK/VDRV1.g$n"
done
wait "$app" 2> /dev/null
[ "$CASE" != windowed ] && darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
set -e
rc=0
python3 -B -I "$HERE/check_result.py" "$WORK/VDRV1.result" 640 480 || rc=1
if [ -s "$WORK/window.txt" ]; then
	python3 -B -I "$HERE/check_shots.py" "$WORK" $(cat "$WORK/window.txt") || rc=1
else
	echo "FAIL: vdrv1: the window \"$TITLE\" was not found"
	rc=1
fi
exit $rc
