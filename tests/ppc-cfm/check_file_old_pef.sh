#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the old-style File Manager fixture (fixture_fileold.h) through the installed LaunchCFMApp on both ppc cores and compares the word that each of
# its steps writes with what <fixture>.expect says. The files that refuse access are made here. Run it as a user that file modes apply to (not
# root). Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_file_old_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" fileold "$OUT/fileold.pef"
fail=0
for core in interpreter jit; do
	run=$OUT/$core
	mkdir -p "$run"
	chmod -R u+rwX "$run"
	rm -rf "$run"
	mkdir -p "$run/old_ro"
	cp "$OUT/fileold.pef" "$run/fileold.pef"
	printf 'x' > "$run/old_noaccess"
	printf 'x' > "$run/old_ro/f"
	chmod 000 "$run/old_noaccess"
	chmod 555 "$run/old_ro"
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$run/fileold.pef" </dev/null > "$OUT/fileold_$core.bin" 2> "$OUT/fileold_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/fileold_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/fileold_$core.bin" "$OUT/fileold.pef.expect" <<'PY'
import struct, sys
data = open(sys.argv[1], "rb").read()
expect = [line.split(" ", 2) for line in open(sys.argv[2]).read().splitlines()]
if len(data) != 4 * len(expect):
    print("FAIL: expected %d bytes, got %d" % (4 * len(expect), len(data))); sys.exit(1)
bad = checked = 0
for n, ((kind, value, label), word) in enumerate(zip(expect, struct.unpack(">%dI" % len(expect), data))):
    value = int(value)
    low = word & 0xffff
    signed = low - 0x10000 if low & 0x8000 else low
    if kind == "any":
        continue
    checked += 1
    ok = {"err": signed == value, "word": word == value & 0xffffffff, "nonzero": low != 0, "positive": 0 < word < 0x80000000}[kind]
    if not ok:
        print("FAIL: step %d (%s): expected %s %d, got 0x%08x (%d)" % (n, label, kind, value, word, signed)); bad += 1
print("%d checks, %d failed" % (checked, bad))
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the old-style File Manager calls"
	else echo "FAIL: $core"; fail=1; fi
done
chmod -R u+rwX "$OUT"
exit $fail
