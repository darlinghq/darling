#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The movie controller test: a pure 68k application (qtplay1) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS. It plays a movie through a component of type 'play' and writes a result record that
# check_result.py checks, once for an Animation movie and once for a Cinepak one.
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
cd "$WORK"
status=0
for codec in rle cvid; do
	cp "$WORK/qtplay1.$codec.mov" "$WORK/qtplay1.mov"
	rm -f "$WORK/QTPLAY1.result"
	set +e
	DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/qtplay1" > "$WORK/run.$codec.log" 2>&1
	rc=$?
	set -e
	echo "$codec:"
	python3 -B -I "$HERE/check_result.py" "$WORK/QTPLAY1.result" $rc || status=1
done
exit $status
