#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The old-style File Manager test: a pure 68k application (files1) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS. In the scratch directory, which is its default directory, it creates, opens, writes, reads, sets the end
# of, renames and deletes a file with the old-style calls (name relative to the default directory), sets and gets its Finder information, makes
# a directory and a working directory for it and repeats the cycle through the working directory's reference number, then calls GetWDInfo,
# GetVInfo, FlushVol, GetVol, SetVol, Eject and CloseWD, and writes a result record that this script checks, with the files left in the
# scratch directory. No display is needed.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   FILES1_ADDRESSING  24 or 32: DARLING_M68K_ADDRESSING for the run
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
# the files of an earlier run
rm -rf "$WORK/files1.dir"
rm -f "$WORK/FIL1.result" "$WORK/f1a" "$WORK/f1b"
cd "$WORK"
set +e
env DARLING_M68K_MODEL=$MODEL ${FILES1_ADDRESSING:+DARLING_M68K_ADDRESSING=$FILES1_ADDRESSING} timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/files1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK" $rc
