#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The partition test: a pure 68k application (partition1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It measures its heap after MaxApplZone, opens a GrafPort and a CGrafPort, makes and disposes of an offscreen world and asks
# for one larger than its partition, and writes a result record that this script checks. Needs a display (DISPLAY or the Wayland variables).
#
#   run.sh <scratch directory> [model] [24]    model is DARLING_M68K_MODEL (default 68030); 24 forces 24-bit addressing
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model] [24]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" ${3:-} > /dev/null
rm -f "$WORK/PARTITION1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/partition1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/PARTITION1.result" $rc
