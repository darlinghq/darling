#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the QuickDraw 3D RAVE fixture (fixture_rave.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and
# the JIT) and checks the 24 bytes it writes. The application imports RAVE calls from the CFM library
# "QuickDraw(TM) 3D Accelerator", which is RAVE.framework here, so without that row of the library map the launch fails before main
# runs. Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_rave_pef.sh <make_fixture, built from make_fixture.c> <output directory>
#
# The output is six big-endian words: the engine QADeviceGetFirstEngine(NULL) finds (not 0), kQANoErr (0) and the revision (1) for
# kQAGestalt_Revision, kQANoErr and a nonzero length for kQAGestalt_ASCIINameLength, and kQAGestaltUnknown (6) for a selector the
# engine does not know.
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" rave "$OUT/rave.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/rave.pef" </dev/null > "$OUT/rave_$core.bin" 2> "$OUT/rave_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/rave_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/rave_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 24:
    sys.exit(1)
w = struct.unpack(">6I", d)
ok = w[0] != 0 and w[1] == 0 and w[2] == 1 and w[3] == 0 and w[4] != 0 and w[5] == 6
sys.exit(0 if ok else 1)
PY
	then echo "PASS: $core: the RAVE imports resolved to RAVE.framework and the calls returned the documented results"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/rave_$core.bin"; fail=1; fi
done
exit $fail
