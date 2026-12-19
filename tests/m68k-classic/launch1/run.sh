#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The launch test: a pure 68k application (launch1) calls _Launch (the Process Manager's LaunchApplication) three times and ends. First the extended block
# with launchContinue names launch1b (the call returns noErr and a process serial number, and the program goes on); then the old form names a
# file that is not there (fnfErr); the result record is written; last the old form names launch1b again, and the call ends launch1 (the file
# LAUNCH1.after is never made). launch1b is a file of Finder type DATA, not an application of type APPL. launch1b is started twice and appends LNB1 to LAUNCH1B.result each time. check_result.py checks the files.
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK/built"
"$HERE/build.sh" "$WORK/built" > /dev/null
rm -f "$WORK/LAUNCH1.result" "$WORK/LAUNCH1.after" "$WORK/LAUNCH1B.result" "$WORK/launch1b" "$WORK/launch1b.rsrc" "$WORK/._launch1b"
cp "$WORK/built/launch1" "$WORK/built/launch1.rsrc" "$WORK/"
# launch1b is the program of a file of Finder type DATA (not APPL) with its resource fork in the AppleDouble sidecar: the Process Manager runs the code of
# the file it is told to launch, whatever the file's type is
: > "$WORK/launch1b"
python3 -B -I "$HERE/mkappledouble.py" "$WORK/built/launch1b.rsrc" "$WORK/._launch1b" DATA LNC1
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/launch1" > "$WORK/run.log" 2>&1
rc=$?
set -e
# the applications that launch1 started run on after it ended: wait for both runs of launch1b
for i in $(seq 1 120); do
	[ "$(stat -c %s "$WORK/LAUNCH1B.result" 2> /dev/null || echo 0)" -ge 8 ] && break
	sleep 1
done
sleep 2
python3 -B -I "$HERE/check_result.py" "$WORK" $rc "$WORK/run.log"
