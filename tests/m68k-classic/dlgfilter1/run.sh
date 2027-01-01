#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The test of the modal filter procedure of a dialog whose record is in the program's own storage (Macintosh Toolbox Essentials, Dialog
# Manager, "Writing an Event Filter Function for Alert and Modal Dialog Boxes"): the procedure gets the update event of the dialog, and the
# event's message and its dialog parameter are the dialog. A pure 68k application (dlgfilter1) launched by the classic launcher in the guest of an
# installed Darling that has ppc in DARLING_EMU_GUESTS. Needs no display.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/DFL1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/dlgfilter1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/DFL1.result" $rc
