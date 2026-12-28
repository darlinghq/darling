#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Compressed resources in a 68k program, with 32-bit and with 24-bit addressing: a compressed CODE segment runs, compressed resources are
# read unpacked and report their unpacked sizes, a missing 'dcmp' is CantDecompress and an unknown header badExtResource.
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
	rm -f "$WORK/DCMP1.result"
	(cd "$WORK" && timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/dcmp1" > "$WORK/run.log" 2>&1) || true
	python3 -B -I - "$WORK/DCMP1.result" "$flags" <<'PY' || { grep -i "compress\|error\|stopped" "$WORK/run.log" | head -5; fail=1; }
import struct, sys
try:
	r = open(sys.argv[1], "rb").read()
except OSError:
	print("FAIL: SIZE flags %s: no result" % sys.argv[2])
	sys.exit(1)
got = struct.unpack(">4s4s4sII4shhhhhhhxx4sI", r[:48])
want = (b"DCM1", b"SEG2", b"ABCD", 304, 304, b"NINE", 0, -186, 0, -185, 0, -185, -186, b"xxxx", 400)
names = ("magic", "segment 2", "data", "SizeRsrc", "MaxSizeRsrc", "type 9 data", "ResError", "missing dcmp", "its handle", "bad header", "its handle", "too long", "dcmp packed by itself", "partial read", "resources unpacked under the VBL task")
bad = [(n, g, w) for n, g, w in zip(names, got, want) if g != w]
for n, g, w in bad:
	print("FAIL: SIZE flags %s: %s is %r, not %r" % (sys.argv[2], n, g, w))
sys.exit(1 if bad else 0)
PY
done
[ $fail = 0 ] && echo "PASS: dcmp1"
exit $fail
