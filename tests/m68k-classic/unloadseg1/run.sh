#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# UnloadSeg with an address of no jump table entry returns and leaves the program running, with 32-bit and with 24-bit addressing.
#   run.sh <scratch directory>          M68K_TC_PREFIX as build.sh
# Needs a Darling with DARLING_PPC and `darling` on PATH. Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory>}")
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
fail=0
for flags in 4080 4000; do
	SIZE_FLAGS=$flags "$HERE/build.sh" "$WORK" > /dev/null
	rm -f "$WORK/UNLOADSEG1.result"
	(cd "$WORK" && timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/unloadseg1" > "$WORK/run.log" 2>&1) || true
	python3 -B -I - "$WORK/UNLOADSEG1.result" "$flags" <<'PY' || { grep -i "LoadSeg\|error\|stopped" "$WORK/run.log" | head -5; fail=1; }
import struct, sys
try:
	r = open(sys.argv[1], "rb").read()
except OSError:
	print("FAIL: SIZE flags %s: no result" % sys.argv[2])
	sys.exit(1)
got = struct.unpack(">4s4sI4s", r[:16])
want = (b"ULS1", b"SEG2", 3, b"SEG2")
names = ("magic", "segment 2", "calls of UnloadSeg that returned", "call afterwards")
bad = [(n, g, w) for n, g, w in zip(names, got, want) if g != w]
for n, g, w in bad:
	print("FAIL: SIZE flags %s: %s is %r, not %r" % (sys.argv[2], n, g, w))
sys.exit(1 if bad else 0)
PY
done
[ $fail = 0 ] && echo "PASS: unloadseg1"
exit $fail
