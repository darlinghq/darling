#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the quit fixtures (fixture_quitres.h) through the installed LaunchCFMApp on both ppc cores and looks at the resource file each
# leaves. Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_quit_res_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
HERE=$(dirname "$(realpath "$0")")
mkdir -p "$OUT"
fail=0
for core in interpreter jit; do
	for ending in exit return crash; do
		run=$OUT/$core-$ending
		rm -rf "$run"
		mkdir -p "$run"
		"$MAKE" "quitres-$ending" "$run/quitres.pef"
		rc=0
		DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
			"/Volumes/SystemRoot$run/quitres.pef" </dev/null > "$run/run.log" 2>&1 || rc=$?
		if python3 -I "$HERE/../m68k-classic/common/check_quit_res.py" "$run/quitres.out" "$ending" "$rc"; then
			echo "PASS: $core: $ending"
		else
			echo "FAIL: $core: $ending"; head -5 "$run/run.log"; fail=1
		fi
	done
done
exit $fail
