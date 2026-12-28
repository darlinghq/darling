#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The test of what the classic launcher reports when a 68k program cannot go on: the instruction words, the registers and the last
# traps. A pure 68k application of our own (report1) is launched in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS, once ending on a line-F word and once on a trap without a routine. Needs a window system (DISPLAY, or
# WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland, in the environment).
#
#   run.sh <scratch directory>
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS or FAIL lines; exit status 0 when both pass.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory>}")
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
status=0
for kind in fline unserved; do
	dir="$WORK/$kind"
	mkdir -p "$dir"
	UNSERVED=$([ $kind = unserved ] && echo 1 || echo 0) "$HERE/build.sh" "$dir" > /dev/null
	set +e
	timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$dir/report1" > "$dir/run.log" 2>&1
	rc=$?
	set -e
	python3 -B -I "$HERE/check_result.py" "$dir/run.log" $rc $kind || status=1
done
exit $status
