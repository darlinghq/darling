#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the CurApRefNum fixture (fixture_curapref.h) through the installed LaunchCFMApp on both ppc cores: an application with a resource fork
# (a .rsrc file next to it) reads CurApRefNum from low memory and PBGetFCBInfo on it names the application's file. Needs a Darling with
# DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_curapref_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" curapref "$OUT/curapref.pef"
# an empty resource fork: the header, 240 reserved and application bytes, and a map without types (Inside Macintosh: More Macintosh Toolbox 1-121)
python3 -I -c 'import struct, sys
header = struct.pack(">4I", 256, 256, 0, 30)
resource_map = header + bytes(8) + struct.pack(">3H", 28, 30, 0xFFFF)
open(sys.argv[1], "wb").write(header + bytes(240) + resource_map)' "$OUT/curapref.pef.rsrc"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/curapref.pef" </dev/null > "$OUT/curapref_$core.bin" 2> "$OUT/curapref_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/curapref_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/curapref_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 38:
    print("expected 38 bytes, got %d" % len(d)); sys.exit(1)
ref, err = struct.unpack(">2h", d[:4])
name = d[5:5 + d[4]]
if ref <= 0 or err != 0 or name != b"curapref.pef":
    print("CurApRefNum %d, PBGetFCBInfo %d, name %r" % (ref, err, name)); sys.exit(1)
PY
	then echo "PASS: $core: PBGetFCBInfo on CurApRefNum names the application's file"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/curapref_$core.bin"; fail=1; fi
done
exit $fail
