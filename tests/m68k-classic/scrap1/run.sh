#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Scrap Manager test: a pure 68k application (scrap1) is launched by the classic launcher in the guest of an installed Darling that
# has ppc in DARLING_EMU_GUESTS. It reads the scrap as it finds it, clears it (ZeroScrap), puts two flavors (PutScrap), reads the
# ScrapStuff record that InfoScrap returns, gets a flavor into a handle (GetScrap), and writes a result record that this script checks.
# No display is needed. The scrap is the clipboard of the Pasteboard Manager, so another program's text on it is read by the application:
# SCRAP1_PRE (text) is put there first by SCRAP1_PUT, and SCRAP1_GET must read the application's text afterwards: both are scrap_tool.c
# built for the guest (32-bit Carbon), which takes put TEXT or get.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   SCRAP1_ADDRESSING  24 or 32: DARLING_M68K_ADDRESSING for the run
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SCP1.result"
cd "$WORK"
PRE=-
if [ -n "$SCRAP1_PUT" ] && [ -n "$SCRAP1_PRE" ]; then
	darling shell "$SCRAP1_PUT" put "$SCRAP1_PRE" > "$WORK/put.log" 2>&1
	PRE=$SCRAP1_PRE
fi
set +e
DARLING_M68K_MODEL=$MODEL ${SCRAP1_ADDRESSING:+DARLING_M68K_ADDRESSING=$SCRAP1_ADDRESSING} timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/scrap1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SCP1.result" $rc "$PRE"
if [ -n "$SCRAP1_GET" ]; then
	darling shell "$SCRAP1_GET" get > "$WORK/get.out" 2> /dev/null || true
	got=$(tr -d '\r' < "$WORK/get.out")
	if [ "$got" != "Hello scrap" ]; then
		echo "FAIL: scrap1"
		echo "  the clipboard holds '$got' after the application's PutScrap, not 'Hello scrap'"
		exit 1
	fi
fi
