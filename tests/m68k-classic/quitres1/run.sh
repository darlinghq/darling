#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds and runs the quit fixtures: a quit writes the resource files the program left open, a crash writes nothing.
set -eu
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
fail=0
for ending in exit return crash; do
	run=$WORK/$ending
	rm -rf "$run"
	mkdir -p "$run"
	"$HERE/build.sh" "$run" > /dev/null
	cd "$run"
	rc=0
	systemd-run --user --scope -q -p MemoryMax=4G env DARLING_M68K_MODEL="$MODEL" timeout 180 darling shell "$LAUNCH" \
		"/Volumes/SystemRoot$run/quitres-$ending" > "$run/run.log" 2>&1 || rc=$?
	if python3 -B -I "$HERE/../common/check_quit_res.py" "$run/quitres.out" $ending $rc; then
		echo "PASS: $ending"
	else
		echo "FAIL: $ending"; head -5 "$run/run.log"; fail=1
	fi
done
exit $fail
