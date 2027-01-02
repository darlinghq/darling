#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the short frame fixture (fixture_shortframe.h) through the installed LaunchCFMApp on both ppc cores. Needs a Darling with
# DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_shortframe_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT/app"
"$MAKE" shortframe "$OUT/app/shortframe.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/shortframe.pef" </dev/null > "$OUT/shortframe_$core.bin" 2> "$OUT/shortframe_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/shortframe_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/shortframe_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
def cstr(at): return d[at:d.index(0, at)]
got = (cstr(64), cstr(128), struct.unpack(">2I", d[192:200])) if len(d) == 1792 + 4 * 6 else len(d)
if got != (b"1 2 3 4 5 6 7", b"11 12 13 14 15", (0x5A00, 0x5A01)):
    print("FAIL: strings and saved words", got); sys.exit(1)
PY
	then echo "PASS: $core: a call from a frame with a 4 word parameter area"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail
