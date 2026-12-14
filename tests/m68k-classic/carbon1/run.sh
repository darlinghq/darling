#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Carbon-backed traps test: a pure 68k application (carbon1) calls a sample of the Toolbox traps that Darling's Carbon implements (the
# Apple Event Manager, the Alias Manager, FindFolder, the Dialog Manager's preloading calls, the colour conversions, the Resource Manager's
# FSp calls, the List Manager, PinRect, ReadDateTime) and writes what they returned to CRB1.result. check_result.py checks the record. The list
# test makes a hidden window, so the guest needs a display: set DISPLAY to an X server of your own (Xvfb) before the run.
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
rm -f "$WORK/CRB1.result" "$WORK/carbon1res" "$WORK/carbon1res.rsrc"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/carbon1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/CRB1.result" $rc "$WORK/run.log"
