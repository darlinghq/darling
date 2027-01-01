#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The file control block test: a pure 68k application (fcb1) opens a file, reads its file control block from the table FCBSPtr points to and the volume
# control block the block names, closes the file and reads the block again. check_result.py checks the record.
#
#   run.sh <scratch directory> [model]     model is DARLING_M68K_MODEL: 68000, 68010, 68020, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#   SIZE_FLAGS      the SIZE flags in hex: 4080 (default, 32-bit addressing) or 4000 (24-bit addressing: the tables must be below 16 MiB)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/FCB1.result"
printf "0123456789" > "$WORK/fcbdata.bin"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/fcb1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/FCB1.result" $rc "$WORK/run.log"
