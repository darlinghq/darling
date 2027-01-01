#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the vertical retrace fixture (fixture_vbl.h) through the installed LaunchCFMApp on both ppc cores: a PEF application installs a
# retrace task with VInstall and waits in a loop of its own code, with no call of the Toolbox in it, until the task has counted 30 retraces.
# The task has to run between two instructions of the loop, so a launcher that runs the tasks only when the program calls the Toolbox
# never ends the run (the timeout below is the failure). The 28 bytes the application writes must say that the task ran 30 or more times,
# with the record it was installed with, never entered while it ran (the task is slow on purpose), that VInstall returned noErr, that the queue of GetVBLQHdr then began with that record, and that the 30 runs took about as many ticks of TickCount (a task
# that ran twice for each retrace, or without a retrace, would count them in half the time). The vbl-rd fixture is the same program with a
# routine descriptor that it built as static data in vblAddr instead of the transition vector. Needs a Darling with ppc in
# DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set).
#
#   check_vbl_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
fail=0
for fixture in vbl vbl-rd; do
"$MAKE" $fixture "$OUT/$fixture.pef"
for core in interpreter jit; do
	run=${fixture}_$core
	DARLING_PPC_CORE=$core timeout -s KILL 60 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/$fixture.pef" </dev/null > "$OUT/$run.bin" 2> "$OUT/$run.err" || {
		echo "FAIL: $run: LaunchCFMApp exited with $? (137 is the timeout: the task never ran)"; head -3 "$OUT/$run.err"; fail=1; continue; }
	if python3 -I - "$OUT/$run.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 28:
    print("expected 28 bytes, got %d" % len(d)); sys.exit(1)
count, arg, ticks, record, err, reentered, head = struct.unpack(">7I", d)
checks = [
    ("the task ran 30 times or more", count >= 30),
    ("the task was given the record it was installed with", arg != 0 and arg == record),
    ("VInstall returned noErr", err & 0xFFFF == 0),
    ("the queue of GetVBLQHdr begins with the installed record", head == record),
    ("the task was never run inside itself while it ran (it takes longer than a retrace)", reentered == 0),
    ("the runs took about as many ticks as there were runs (not a run for each of two sources)", 24 <= ticks <= 8 * count),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
if bad:
    print("count %d, ticks %d" % (count, ticks))
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $run: the retrace task ran in a program that never calls the Toolbox"
	else echo "FAIL: $run: unexpected output"; od -An -tx1 "$OUT/$run.bin"; fail=1; fi
done
done
exit $fail
