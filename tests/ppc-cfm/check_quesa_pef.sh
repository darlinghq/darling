#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the QuickDraw 3D fixture (fixture_quesa.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and
# the JIT) and checks the 36 bytes it writes. The application imports QuickDraw 3D calls from the CFM library
# "QuickDraw(TM) 3D", which is Quesa.framework here, so without that row of the library map, or with one of the names
# missing, the launch fails before main runs. Needs a Darling with DARLING_PPC and the `darling` command on PATH
# (DPREFIX set).
#
#   check_quesa_pef.sh <make_fixture, built from make_fixture.c> <output directory>
#
# The output is nine big-endian words: Q3Initialize kQ3Success (1), Q3IsInitialized kQ3True (1), Q3GetVersion kQ3Success (1) with
# a nonzero major version (it is the version of Quesa, not 1.6) and a minor version, the new attribute set (not 0), its reference count 1, Q3Object_Dispose kQ3Success (1) and Q3Exit
# kQ3Success (1).
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" quesa "$OUT/quesa.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/quesa.pef" </dev/null > "$OUT/quesa_$core.bin" 2> "$OUT/quesa_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/quesa_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/quesa_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 36:
    sys.exit(1)
w = struct.unpack(">9I", d)
ok = w[0] == 1 and w[1] == 1 and w[2] == 1 and w[3] != 0 and w[5] != 0 and w[6] == 1 \
    and w[7] == 1 and w[8] == 1
sys.exit(0 if ok else 1)
PY
	then echo "PASS: $core: the QuickDraw 3D imports resolved to Quesa and the calls returned the documented results"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/quesa_$core.bin"; fail=1; fi
done
exit $fail
