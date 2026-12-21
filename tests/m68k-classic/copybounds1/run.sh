#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The caller-owned BitMap bounds test.
#
#   run.sh <scratch directory> [model]      model is DARLING_M68K_MODEL: 68000 (default), 68010, 68020, 68030, 68040 (the application is
#                                           24-bit whatever the model)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68000}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/COPYBOUNDS1.result"
cd "$WORK"
set +e
systemd-run --user --scope -q -p MemoryMax=4G env DARLING_M68K_MODEL="$MODEL" timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/copybounds1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/COPYBOUNDS1.result" $rc
