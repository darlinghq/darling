#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
# Runs the fixture of the startup globals in 68K code of a PowerPC application (fixture_lowmem68k.h) through the installed LaunchCFMApp on both
# ppc cores. Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set), as check_sane68k_pef.sh does.
#
#   check_lowmem68k_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT/app"
"$MAKE" lowmem68k "$OUT/app/lowmem68k.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/lowmem68k.pef" </dev/null > "$OUT/app/$core.bin" 2> "$OUT/app/$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/app/$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/app/$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 24:
    print("FAIL: length", len(d)); sys.exit(1)
v = struct.unpack(">3I6H", d)
lmget, timing, dpi, quotient = tuple(x & 0xFFFF for x in v[:3]), v[3:6], v[6:8], v[8]
bad = []
if 0 in timing or timing != (4166, 1000, 1000):
    bad.append("TimeDBRA, TimeSCCDB and TimeSCSIDB are %d, %d and %d, not 4166, 1000 and 1000 (GUESS.tsv C176)" % timing)
if lmget != timing:
    bad.append("the LMGet calls give %d, %d and %d, 68K code reads %d, %d and %d" % (lmget + timing))
if dpi != (72, 72):
    bad.append("ScrVRes and ScrHRes are %d and %d, not 72 dots per inch" % dpi)
if quotient != 1000000 // 4166:
    bad.append("1000000 / TimeDBRA is %d" % quotient)
for b in bad:
    print("FAIL:", b)
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the startup globals in 68K code of a PowerPC application"
	else fail=1; fi
done
exit $fail
