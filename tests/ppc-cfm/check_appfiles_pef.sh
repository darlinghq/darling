#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the application files fixture (fixture_appfiles.h) through the installed LaunchCFMApp on both ppc cores: a PowerPC program without
# high-level events is started with two documents and reads them through CountAppFiles, GetAppFiles and ClrAppFiles. Needs a Darling with
# ppc in DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set).
#
#   check_appfiles_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT/docs"
"$MAKE" appfiles "$OUT/appfiles.pef"
printf FIRSTDOC > "$OUT/docs/first.txt"
printf SECONDDC > "$OUT/docs/second one"
python3 -B -I - "$OUT/docs" <<'PY'
import os, sys
for name in ("first.txt", "second one"):
	os.setxattr(os.path.join(sys.argv[1], name), "user.com.apple.FinderInfo", b"TEXTTEST" + bytes(24))
PY
fail=0
for core in interpreter jit; do
	for mode in open print; do
		run=appfiles_${core}_$mode
		DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
			"/Volumes/SystemRoot$OUT/appfiles.pef" $([ $mode = print ] && echo -print) "/Volumes/SystemRoot$OUT/docs/first.txt" "/Volumes/SystemRoot$OUT/docs/second one" \
			</dev/null > "$OUT/$run.bin" 2> "$OUT/$run.err" || { echo "FAIL: $run: LaunchCFMApp exited with $?"; head -3 "$OUT/$run.err"; fail=1; continue; }
		if python3 -I - "$OUT/$run.bin" "$mode" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 244:
	sys.exit("expected 244 bytes, got %d" % len(d))
got = [struct.unpack(">hh", d[:4])]
for at in (4, 88):
	opened, text, record = struct.unpack(">i8s72s", d[at:at + 84])
	got.append((opened, text, struct.unpack(">4s", record[2:6])[0], record[9:9 + record[8]]))
cleared = d[172:]
got.append((cleared[2:6], cleared[9:9 + cleared[8]]))
want = [(1 if sys.argv[2] == "print" else 0, 2), (0, b"FIRSTDOC", b"TEXT", b"first.txt"), (0, b"SECONDDC", b"TEXT", b"second one"),
	(bytes(4), b"first.txt")]
if got != want:
	sys.exit("got %r" % got)
PY
		then echo "PASS: $run"
		else echo "FAIL: $run: unexpected output"; fail=1; fi
	done
done
exit $fail
