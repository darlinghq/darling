#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The window stacking test: a pure 68k application (stack1, a SIZE resource without the 32-bit flag, so a 24-bit application) is launched by the
# classic launcher in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. It makes window A in front, window B behind all the
# windows (behind NIL) and window C behind A, all visible, and writes the window list as the Window Manager has it to a result record, then waits for
# events. While it waits, this script reads the window system's stacking order (X11: _NET_CLIENT_LIST_STACKING of the window manager; needs an EWMH
# window manager) and check_result.py checks both: the list is A, C, B, and on X11 the windows are stacked that way on the screen (B at the bottom,
# then C, then A on top). Wayland has no way to read or set the stacking order of a client's windows, and its compositor gives a window that it
# maps the focus, which the Window Manager follows: only the windows of the list are checked there.
# Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040 (the application is
#                                           24-bit whatever the model)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
HOLD_PASSES=${HOLD_PASSES:-300} "$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/STACK1.result" "$WORK/stacking.txt"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/stack1" > "$WORK/run.log" 2>&1 &
app=$!
for i in $(seq 90); do [ -s "$WORK/STACK1.result" ] && break; sleep 1; done
sleep 4
: > "$WORK/stacking.txt"
if [ "${DARLING_APPKIT_BACKEND:-}" != wayland ] && [ -n "${DISPLAY:-}" ]; then
	# EWMH: the client windows from the bottom to the top
	ids=$(xprop -root _NET_CLIENT_LIST_STACKING 2>/dev/null | sed -n 's/.*# //p' | tr -d ',')
	for id in $ids; do
		xprop -id "$id" _NET_WM_NAME 2>/dev/null | sed -n 's/^_NET_WM_NAME.* = "\(.*\)"$/\1/p'
	done > "$WORK/stacking.txt"
fi
kill "$app" 2> /dev/null
wait "$app" 2> /dev/null
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/STACK1.result" "$WORK/stacking.txt" "${DARLING_APPKIT_BACKEND:-x11}"
