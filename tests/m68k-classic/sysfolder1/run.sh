#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The System Folder test: a pure 68k application (sysfolder1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It reads the blessed folder's directory ID from the Finder information of the volume, makes, writes and reads back a file there and in
# the folder Preferences of it, and writes a result record that check_result.py checks. The script then reads the file from the guest. It needs no window
# system when the classic screen is not used; the program has the screen to itself, so a window system is needed (DISPLAY, or WAYLAND_DISPLAY with
# DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SYSFOLDER1.result"
cd "$WORK"
darling shell true > /dev/null 2>&1 || sleep 3
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/sysfolder1" > "$WORK/run.log" 2>&1
set -e
rc=0
python3 -B -I "$HERE/check_result.py" "$WORK/SYSFOLDER1.result" || rc=1
# the file is in the user's classic System Folder, which is not part of /System
darling shell sh -c 'cat "$HOME/Library/Classic/System Folder/Preferences/SYSF1 Prefs"' > "$WORK/prefs.out" 2> /dev/null || true
if [ "$(cat "$WORK/prefs.out" 2> /dev/null)" != SYSFOLD1 ]; then
	echo "FAIL: sysfolder1: the preferences file is not in the user's classic System Folder (Library/Classic/System Folder/Preferences)"
	rc=1
fi
exit $rc
