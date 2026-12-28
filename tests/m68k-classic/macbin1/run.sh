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
# The program lies inside the prefix, whose overlay mount gets a new device number each time: the prefix is shut down between the two
# starts, so that what the first one wrote has to be found again after that.
G=/Users/Shared/macbin1-fixture
H=/Volumes/SystemRoot$WORK
printf 'near' > "$WORK/beside"
darling shell /bin/sh -c "rm -rf $G && mkdir -p $G && cp '$H/macbin1.bin' '$H/beside' $G/ && cp '$H/macbin1.bin' '$H/original.bin'"
for start in first second; do
	rm -f "$WORK/$start.result"
	timeout 180 darling shell /bin/sh -c "cd $G && rm -f MACBIN1.result && $LAUNCH $G/macbin1.bin; cp MACBIN1.result '$H/$start.result'" \
		> "$WORK/$start.log" 2>&1 || true
	[ -f "$WORK/$start.result" ] || { echo "FAIL: $start start wrote no result"; cat "$WORK/$start.log"; exit 1; }
	[ $start = second ] || darling shutdown
done
head -c 300 "$WORK/original.bin" > "$WORK/truncated.bin"
timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/truncated.bin" > "$WORK/truncated.log" 2>&1 && { echo "FAIL: a truncated file ran"; exit 1; }
darling shell /bin/sh -c "cmp $G/macbin1.bin '$H/original.bin' && rm -rf $G" || { echo "FAIL: the MacBinary file was changed"; exit 1; }
python3 -B -I "$HERE/check_result.py" "$WORK" MBN1 4567 "$(stat -c %s "$WORK/macbin1.rsrc")"
echo "PASS: macbin1"
