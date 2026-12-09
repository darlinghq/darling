#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs the MACE fixture (fixture_mace.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and the JIT) and
# checks the 72 bytes it writes: the application imports Exp1to3 and Exp1to6 from InterfaceLib, so without the two names the
# launch fails before main runs. Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_mace_pef.sh <make_fixture, built from make_fixture.c> <output directory>
#
# The output is 24 bytes of Exp1to3 over 4 packets, 24 bytes of the same data expanded in two calls of 2 packets that share a
# state block, and 24 bytes of Exp1to6 over 4 packets. The first two are equal (the state block continues the stream), no
# block is the zero of the untouched data section, and the 6:1 expansion differs from the 3:1 one (other packets).
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" mace "$OUT/mace.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/mace.pef" </dev/null > "$OUT/mace_$core.bin" 2> "$OUT/mace_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/mace_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/mace_$core.bin" <<'PY'
import sys
d = open(sys.argv[1], "rb").read()
ok = len(d) == 72
a, b, c = d[0:24], d[24:48], d[48:72]
ok = ok and a == b and any(a) and any(c) and a != c and a != bytes([a[0]]) * 24
sys.exit(0 if ok else 1)
PY
	then echo "PASS: $core: Exp1to3 and Exp1to6 resolved through InterfaceLib and expanded the packets"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/mace_$core.bin"; fail=1; fi
done
exit $fail
