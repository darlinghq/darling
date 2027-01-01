#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The VBL task removal test: a pure 68k application (vblremove1) installs and removes a VBL task over and over and looks at the vblCount of the removed task.
# The result record is checked by check_result.py.
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
failed=0
for flags in 4000 4080; do  # 24-bit and 32-bit addressing (the SIZE resource's is32BitCompatible)
	echo "SIZE flags $flags"
	SIZE_FLAGS=$flags "$HERE/build.sh" "$WORK" > /dev/null
	rm -f "$WORK/VBR1.result"
	cd "$WORK"
	set +e
	DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/vblremove1" > "$WORK/run.log" 2>&1
	rc=$?
	python3 -B -I "$HERE/check_result.py" "$WORK/VBR1.result" $rc "$WORK/run.log" || failed=1
	set -e
done
exit $failed
