#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Resource Manager's check-load vector ($A0FC): a pure 68k application (rsrchook1) patches the vector with SetTrapAddress and gets resources
# and a segment through it. The routine it puts there is entered at load time with A2 at the reference of the resource in the map of its file and
# A4 at the map's handle, reads the packed bytes from the file with a Read call on the map's file reference number, and gives an empty handle a block
# with ReallocateHandle; it also chains to the default routine. check_result.py checks the result record.
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   SIZE_FLAGS      the SIZE flags in hex: 0080 (default, 32-bit addressing) or 4000 (24-bit addressing; the packed segment is not called)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/RSRCHOOK1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/rsrchook1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/RSRCHOOK1.result" $rc "$WORK/run.log" "$WORK/rsrchook1.rsrc" "${SIZE_FLAGS:-0080}"
