#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Standard File redraw test: a pure 68k application (sfredraw1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It shows SFPGetFile's dialog in a folder of eight folders, opens the first one with a double click and cancels; it makes a marker file before
# the click and after the folder was opened and waits two seconds each time, in which this script takes a screenshot. check_result.py compares them: the list of the
# second folder has to be on the screen as the first one's was. Needs a window system, the one of the environment of the caller (DISPLAY for x11, with a window
# manager; WAYLAND_DISPLAY, XDG_RUNTIME_DIR and DARLING_APPKIT_BACKEND=wayland for wayland), and ImageMagick's import (x11) or grim (wayland).
#
#   run.sh <scratch directory> [model] [x11|wayland]       model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [x11|wayland]}")
MODEL=${2:-68030}
MODE=${3:-x11}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
# the folders the dialog is shown in: sfdir holds sfa1 to sfa8, and sfa1 holds sfb1 to sfb8 (names of the same length, so that the lists look alike)
for i in 1 2 3 4 5 6 7 8; do mkdir -p "$WORK/sfdir/sfa$i"; mkdir -p "$WORK/sfdir/sfa1/sfb$i"; done
rm -f "$WORK"/SFREDRAW1.result "$WORK"/SFREDRAW1.m0 "$WORK"/SFREDRAW1.m2 "$WORK"/shot0.png "$WORK"/shot2.png
cd "$WORK"
shot() {
	if [ "$MODE" = wayland ]; then grim "$1"; else import -window root "$1"; fi
}
wait_for() {
	for i in $(seq 300); do
		[ -e "$1" ] && return 0
		kill -0 "$GUEST" 2>/dev/null || return 1
		sleep 0.2
	done
	return 1
}
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/sfredraw1" > "$WORK/run.log" 2>&1 &
GUEST=$!
if wait_for "$WORK/SFREDRAW1.m0"; then sleep 0.5; shot "$WORK/shot0.png"; fi
if wait_for "$WORK/SFREDRAW1.m2"; then sleep 0.5; shot "$WORK/shot2.png"; fi
wait $GUEST
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SFREDRAW1.result" $rc "$WORK/shot0.png" "$WORK/shot2.png"
