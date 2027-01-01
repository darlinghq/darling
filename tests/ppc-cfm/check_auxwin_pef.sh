#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the GetAuxWin fixture (fixture_auxwin.h) through the installed LaunchCFMApp on both ppc cores and checks the 24 bytes it writes: GetAuxWin
# answers FALSE and a handle of the default auxiliary window record, whose awCTable is a handle of a window color table of 13 entries (ctSize 12,
# the last entry's part code 12). Needs a Darling with ppc in DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set).
#
#   check_auxwin_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" auxwin "$OUT/auxwin.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/auxwin.pef" </dev/null > "$OUT/auxwin_$core.bin" 2> "$OUT/auxwin_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/auxwin_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/auxwin_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 24:
    print("expected 24 bytes, got %d" % len(d)); sys.exit(1)
result, handle, record, table_handle, ctsize, last_code = struct.unpack(">6I", d)
checks = [
    ("GetAuxWin answers FALSE for a window with no table of its own", result & 0xFF == 0),
    ("awHndl is a handle", handle != 0 and record != 0),
    ("awCTable is a handle", table_handle != 0),
    ("the window color table has 13 entries (ctSize 12)", ctsize == 12),
    ("the last entry is the part code 12", last_code == 12),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: GetAuxWin gives the default auxiliary window record"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/auxwin_$core.bin"; fail=1; fi
done
exit $fail
