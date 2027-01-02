#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The low-memory test: a classic program may read and write the RAM below 16 MiB, 68k and PowerPC alike, as on the computers it was written
# for. Both fixtures of build.sh run in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null || exit 1
cd "$WORK" || exit 1
status=0
for app in lowram1 lowramppc; do
	DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/$app" > "$WORK/$app.log" 2>&1
	rc=$?
	[[ $rc == 0 ]] || { echo "FAIL $app: exit status $rc"; cat "$WORK/$app.log"; status=1; }
done
[[ $status == 0 ]] && echo PASS
exit $status
