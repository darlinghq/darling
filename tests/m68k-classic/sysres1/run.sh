#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The System resources test: a pure 68k application (sysres1) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. The launcher puts Darling's System resources (ClassicSystem.rsrc) after the application's own resource file in
# the chain, as a System file was. The application reads DLOG -3999 and -4000 (the Standard File dialog templates) and PAT# 0 with GetResource
# and with Get1Resource and writes what it got to a result record that check_result.py checks: GetResource finds them, Get1Resource, which
# searches the current resource file only, does not, and a resource of the application's own wins (second run, OWN_DLOG=1). No display is needed.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
status=0
for own in 0 1; do
	dir=$WORK/own$own
	mkdir -p "$dir"
	OWN_DLOG=$own "$HERE/build.sh" "$dir" > /dev/null
	rm -f "$dir/SYR1.result"
	cd "$dir"
	set +e
	DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$dir/sysres1" > "$dir/run.log" 2>&1
	rc=$?
	set -e
	python3 -B -I "$HERE/check_result.py" "$dir/SYR1.result" $rc $own || status=1
done
exit $status
