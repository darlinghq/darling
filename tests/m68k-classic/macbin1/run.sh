#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# A program started from a MacBinary file: its own file has the forks, lengths, type and creator the header gives, the files beside it are
# found, what it writes in its resource fork is there on the next start, the MacBinary file stays as it was, and a truncated one is refused.
#   run.sh <scratch directory>          M68K_TC_PREFIX as build.sh
# Needs a Darling with DARLING_PPC and `darling` on PATH. Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory>}")
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/MACBIN1.result" "$WORK"/first.result
printf 'near' > "$WORK/beside"
cp "$WORK/macbin1.bin" "$WORK/original.bin"
cd "$WORK"
for start in first second; do
	timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/macbin1.bin" > "$WORK/$start.log" 2>&1 || true
	mv "$WORK/MACBIN1.result" "$WORK/$start.result" 2>/dev/null || { echo "FAIL: $start start wrote no result"; cat "$WORK/$start.log"; exit 1; }
done
head -c 300 "$WORK/original.bin" > "$WORK/truncated.bin"
timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/truncated.bin" > "$WORK/truncated.log" 2>&1 && { echo "FAIL: a truncated file ran"; exit 1; }
cmp "$WORK/original.bin" "$WORK/macbin1.bin" || { echo "FAIL: the MacBinary file was changed"; exit 1; }
python3 -B -I "$HERE/check_result.py" "$WORK" MBN1 4567 "$(stat -c %s macbin1.rsrc)"
echo "PASS: macbin1"
