#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the fixture of a program with import libraries of its own (fixture_applibs.h) through the installed LaunchCFMApp on
# both ppc cores. Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_applibs_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
rm -rf "$OUT"
mkdir -p "$OUT"
"$MAKE" applibs "$OUT/files"
# the Finder type of a shared library
python3 -I -c 'import os, sys
for f in sys.argv[1:]:
    os.setxattr(f, "user.com.apple.FinderInfo", b"shlb????" + bytes(24))' "$OUT"/files/*.shlb "$OUT"/files/libs/*.shlb
fail=0
for core in interpreter jit; do
	for run in app:'ABCM*kWcba' load:'AB('; do
		program=${run%%:*}
		got=$(DARLING_PPC_CORE=$core timeout 120 darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
			"/Volumes/SystemRoot$OUT/files/$program" </dev/null 2> "$OUT/${program}_$core.err") || true
		if [ "$got" = "${run#*:}" ]; then
			echo "PASS: $core: $program wrote $got"
		else
			echo "FAIL: $core: $program wrote '$got', expected '${run#*:}'"; head -3 "$OUT/${program}_$core.err"; fail=1
		fi
	done
done
exit $fail
