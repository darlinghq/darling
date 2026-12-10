#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the System file resources fixture (fixture_sysres.h) through the installed LaunchCFMApp on both ppc cores and checks the 24 bytes it writes:
# GetResource finds the dialog templates of the Standard File Package, DLOG -3999 and -4000, which classic programs read to place the dialog (Inside
# Macintosh: Files, "Standard File Package"), returns the same handle again and has no DLOG -3998.
# Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_sysres_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" sysres "$OUT/sysres.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/sysres.pef" </dev/null > "$OUT/sysres_$core.bin" 2> "$OUT/sysres_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/sysres_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/sysres_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 24:
    print("expected 24 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">8hII", d)
rect_put, rect_get, missing, same = w[0:4], w[4:8], w[8], w[9]
checks = [
    ("DLOG -3999 is the 348 x 176 rectangle at 0, 0 of the SFPutFile dialog", rect_put == (0, 0, 176, 348)),
    ("DLOG -4000 is the 348 x 162 rectangle at 0, 0 of the SFGetFile dialog", rect_get == (0, 0, 162, 348)),
    ("DLOG -3998 is not a resource", missing == 0),
    ("a second GetResource of DLOG -3999 gives the same handle", same == 0),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the Standard File dialog templates DLOG -3999 and -4000"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/sysres_$core.bin"; fail=1; fi
done
exit $fail
