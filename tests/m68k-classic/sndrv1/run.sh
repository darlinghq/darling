#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Sound Driver test: a pure 68k application (sndrv1) is launched by the classic launcher in the guest of an installed Darling. It uses the old
# Sound Driver the way programs of the 1980s do (code1.s) and writes a result record that this script checks. With GUEST_ENV (NAME=value ...) the
# guest is pointed at a sound server (a private one: XDG_RUNTIME_DIR), and RECORDER is a command that starts a recording of its output into a file and
# prints its PID on the first line; the script then also checks that file with check_capture.py (the frequencies of the square wave and of the four
# tones).
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   CAPTURE=<file>  with RECORDER: the recording's path
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SDV1.result"
cd "$WORK"
REC_PID=
if [ -n "${RECORDER:-}" ]; then
	REC_PID=$($RECORDER | head -1)
fi
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell env $GUEST_ENV "$LAUNCH" "/Volumes/SystemRoot$WORK/sndrv1" > "$WORK/run.log" 2>&1
rc=$?
set -e
if [ -n "$REC_PID" ]; then
	sleep 1
	kill "$REC_PID" 2>/dev/null || true
fi
python3 -B -I "$HERE/check_result.py" "$WORK/SDV1.result" $rc "$WORK/run.log"
if [ -n "$REC_PID" ] && [ -n "${CAPTURE:-}" ]; then
	python3 -B -I "$HERE/check_capture.py" "$CAPTURE"
fi
