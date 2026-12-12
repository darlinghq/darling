#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Printing Manager test: a pure 68k application (print1) is launched by the classic launcher in the guest of an installed Darling that has
# ppc in DARLING_EMU_GUESTS. It asks whether _PrGlue is a trap, opens the Printing Manager, makes a default print record and validates it,
# opens a document whose job names the file PRT1.pdf, draws two pages in the printing port, closes the document and writes a result record
# (PRT1.result) of what PrError said after each call. This script checks the record and the PDF document the pages went to. No display is needed.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   PRINT1_ADDRESSING  24 or 32: DARLING_M68K_ADDRESSING for the run
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/PRT1.result" "$WORK/PRT1.pdf"
cd "$WORK"
set +e
env DARLING_M68K_MODEL=$MODEL ${PRINT1_ADDRESSING:+DARLING_M68K_ADDRESSING=$PRINT1_ADDRESSING} timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/print1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/PRT1.result" $rc "$WORK/PRT1.pdf"
