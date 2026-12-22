#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the Window Manager update-family import fixture through the installed LaunchCFMApp on both PowerPC cores. Resolution of every
# InterfaceLib import is required before main can call CheckUpdate and write its result.
#
#   check_window_update_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" window-update "$OUT/window-update.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/window-update.pef" </dev/null > "$OUT/window-update_$core.out" 2> "$OUT/window-update_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/window-update_$core.err"; fail=1; continue; }
	if grep -qx "window update imports done" "$OUT/window-update_$core.out"; then
		echo "PASS: $core: the Window Manager update family resolved through InterfaceLib"
	else
		echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/window-update_$core.out"; fail=1
	fi
done
exit $fail
