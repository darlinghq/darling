#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The sound test: a pure 68k application (sndalign1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It plays a double-buffered square wave through the Sound Manager's traps, whose double-back procedure the Sound
# Manager calls from the thread of the channel, and writes a result record that this script checks. With RECORD=<file> the script also records
# the sound output of a private PipeWire null sink and checks that it is not silent and has the tone's pitch: GUEST_ENV names the
# assignments (NAME=value ...) that point the guest at that sound server (XDG_RUNTIME_DIR), and RECORDER is a command that starts the
# recording into the file and prints the PID to stop on its first line (see the sound test of tests/ppc-cfm/mm68k-sound).
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010 (24-bit addressing: the channel must lie in the record heap), 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SNDALIGN1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell env $GUEST_ENV "$LAUNCH" "/Volumes/SystemRoot$WORK/sndalign1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SNDALIGN1.result" $rc $MODEL
