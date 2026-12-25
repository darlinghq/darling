#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs the CarbonLib fixture (fixture_carbonlib.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and
# the JIT) and checks the 28 bytes it writes. The application imports Drag Manager, Notification Manager, Appearance
# Manager, Dialog Manager, text utility and operating-system utility calls from CarbonLib, so without any one of the names
# the launch fails before main runs. Needs a
# Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_carbonlib_pef.sh <make_fixture, built from make_fixture.c> <output directory>
#
# The output is seven big-endian words: VisibleLength 2, CompareString -1, Dequeue of an element that is not queued qErr (-1),
# NMRemove of a request that is not of nmType nmTypErr (-299), CountDragItems of drag 0 badDragRefErr (-1850),
# ApplyThemeBackground of kind 99 paramErr (-50), AppendDialogItemList of no dialog paramErr (-50). The ones of the calls that
# return a short are compared in their low 16 bits.
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" carbonlib "$OUT/carbonlib.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/carbonlib.pef" </dev/null > "$OUT/carbonlib_$core.bin" 2> "$OUT/carbonlib_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/carbonlib_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/carbonlib_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 28:
    sys.exit(1)
w = struct.unpack(">7I", d)
short = lambda v: v & 0xFFFF
ok = w[0] == 2 and short(w[1]) == 0xFFFF and short(w[2]) == 0xFFFF and short(w[3]) == (-299 & 0xFFFF) \
    and short(w[4]) == (-1850 & 0xFFFF) and w[5] == (-50 & 0xFFFFFFFF) and short(w[6]) == (-50 & 0xFFFF)
sys.exit(0 if ok else 1)
PY
	then echo "PASS: $core: the CarbonLib imports resolved and the calls returned the documented results"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/carbonlib_$core.bin"; fail=1; fi
done
exit $fail
