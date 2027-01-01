#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the fixture of SANE in 68K code of a PowerPC application (fixture_sane68k.h) through the installed LaunchCFMApp. Needs a Darling
# with DARLING_PPC and the `darling` command on PATH (DPREFIX set), as check_mbar_pef.sh does.
#
#   check_sane68k_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT/app"
"$MAKE" sane68k "$OUT/app/sane68k.pef"
if ! timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
	"/Volumes/SystemRoot$OUT/app/sane68k.pef" </dev/null > "$OUT/app/sum.bin" 2> "$OUT/app/err.txt"; then
	echo "FAIL: LaunchCFMApp exited with an error"; head -3 "$OUT/app/err.txt"; exit 1
fi
if [ "$(od -An -tx1 "$OUT/app/sum.bin" | tr -d ' ')" != 00000005 ]; then
	echo "FAIL: 3 + 2 by _FP68K gives $(od -An -tx1 "$OUT/app/sum.bin")"; head -3 "$OUT/app/err.txt"; exit 1
fi
echo "PASS: sane68k"
