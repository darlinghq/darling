#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The run-loop test: a pure 68k application (run2) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. It starts the Toolbox, opens a window, draws in it with QuickDraw and reads the pixels back,
# takes a posted mouse-down and key-down through WaitNextEvent, calls a second segment through the jump table (_LoadSeg) and ends
# with _ExitToShell, after writing a result record that this script checks. With a display, the window is photographed while the
# application waits (screenshot.py), on X11 or on Wayland.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   RUN2_SHOT       x11 or wayland: also photograph the window (DISPLAY, or XDG_RUNTIME_DIR and WAYLAND_DISPLAY, name the session)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
HOLD=0
[ -n "$RUN2_SHOT" ] && HOLD=400
mkdir -p "$WORK"
HOLD_PASSES=$HOLD "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/RUN2.result"
cd "$WORK"
if [ -n "$RUN2_SHOT" ]; then
	( sleep 22; python3 -B -I "$HERE/screenshot.py" "$RUN2_SHOT" "$WORK/shot.png" > "$WORK/shot.log" 2>&1 ) &
	SHOT=$!
fi
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/run2" > "$WORK/run.log" 2>&1
rc=$?
[ -n "$SHOT" ] && wait $SHOT
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/RUN2.result" $rc "$WORK/shot.log" ${RUN2_SHOT:+shot}
