#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The launcher on an application that is only its AppleDouble sidecar: the file launch1b has no data file, only "._launch1b" (what an archive tool leaves
# of an application with a resource fork and no data fork). Such a file is a file with an empty data fork (Inside Macintosh: Files); the launcher
# makes the empty data file, as Darling's File Manager does when a program opens one of the file's forks, and runs the program, which appends LNB1 to
# LAUNCH1B.result. A sidecar that is not an AppleDouble file makes no file, and the launch fails as it did.
#
#   run_sidecar.sh <scratch directory>
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run_sidecar.sh <scratch directory>}")
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK/built" "$WORK/only" "$WORK/bad"
"$HERE/build.sh" "$WORK/built" > /dev/null
rm -f "$WORK/only/launch1b" "$WORK/only/LAUNCH1B.result" "$WORK/bad/launch1b" "$WORK/bad/._launch1b"
python3 -B -I "$HERE/mkappledouble.py" "$WORK/built/launch1b.rsrc" "$WORK/only/._launch1b" APPL LNC1
cp "$WORK/only/._launch1b" "$WORK/bad/._launch1b"
printf 'not an AppleDouble file' > "$WORK/bad/._launch1b"
cd "$WORK"
set +e
timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/only/launch1b" > "$WORK/run-only.log" 2>&1
rc_only=$?
timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/bad/launch1b" > "$WORK/run-bad.log" 2>&1
rc_bad=$?
set -e
fail=0
if [ "$rc_only" != 0 ] || [ "$(cat "$WORK/only/LAUNCH1B.result" 2> /dev/null)" != LNB1 ]; then
	echo "FAIL: the application that is only its sidecar did not run (status $rc_only)"
	grep LaunchCFMApp "$WORK/run-only.log" || true
	fail=1
fi
if [ "$rc_bad" = 0 ] || [ -e "$WORK/bad/launch1b" ]; then
	echo "FAIL: a sidecar that is not an AppleDouble file made a file (status $rc_bad)"
	fail=1
fi
[ "$fail" = 0 ] && echo "PASS: launch1 sidecar"
exit $fail
