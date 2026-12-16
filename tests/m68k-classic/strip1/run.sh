#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The StripAddress test: a pure 68k application (strip1) passes the address 0xE4B2C208 to _StripAddress and checks what comes back: the address as it
# is with 32-bit addressing (every bit is address), the address with its high byte cleared with 24-bit addressing (Inside Macintosh: Memory, Address Mode).
# The addressing mode is DARLING_M68K_ADDRESSING; both are run. The result record is checked by check_result.py.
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
"$HERE/build.sh" "$WORK" > /dev/null
cd "$WORK"
status=0
for BITS in 32 24; do
	rm -f "$WORK/STRIP1.result"
	set +e
	DARLING_M68K_ADDRESSING=$BITS DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/strip1" > "$WORK/run.log" 2>&1
	rc=$?
	set -e
	python3 -B -I "$HERE/check_result.py" "$WORK/STRIP1.result" $rc "$WORK/run.log" $BITS || status=1
done
exit $status
