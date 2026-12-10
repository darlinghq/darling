#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the System resources fixture (fixture_sysres.h) through the installed LaunchCFMApp on both ppc cores and checks the 40 bytes it writes. The
# classic launcher puts Darling's System resources (ClassicSystem.rsrc) after the application's own resource file in the resource chain, as a System
# file was: GetResource finds the Standard File dialog templates DLOG -3999 and -4000 (Inside Macintosh: Files, "Standard File Package") and the
# pattern list PAT# 0 although the application has no such resources, Get1Resource, which searches the current resource file only, does not, and
# a resource of the application's own with the same ID wins (the second run gives the application a sidecar resource file with its own DLOG -3999).
# Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_sysres_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
HERE=$(dirname "$(realpath "$0")")
RSRC_COMPILE=$HERE/../../src/frameworks/Carbon/Classic/resources/rsrc_compile.py
mkdir -p "$OUT"
"$MAKE" sysres "$OUT/sysres.pef"
cp "$OUT/sysres.pef" "$OUT/sysres_app.pef"
cat > "$OUT/sysres_app.r" <<'R'
data 'DLOG' (-3999, "the application's own") {
    $"0000 0000 0064 00C8 0001 0100 0000 0000 0000 F061 0000"
};
R
python3 -I "$RSRC_COMPILE" "$OUT/sysres_app.pef.rsrc" "$OUT/sysres_app.r"
fail=0
for variant in plain app; do
for core in interpreter jit; do
	name=sysres_$variant
	[ "$variant" = plain ] && file=sysres.pef || file=sysres_app.pef
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/$file" </dev/null > "$OUT/${name}_$core.bin" 2> "$OUT/${name}_$core.err" || {
		echo "FAIL: $variant $core: LaunchCFMApp exited with $?"; head -3 "$OUT/${name}_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/${name}_$core.bin" "$variant" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
variant = sys.argv[2]
if len(d) != 40:
    print("expected 40 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">8h6I", d)
rect_put, rect_get, missing, same, get1_put, get1_pat, get_pat, first = w[0:4], w[4:8], w[8], w[9], w[10], w[11], w[12], w[13]
own = variant == "app"
checks = [
    ("DLOG -3999 is the 348 x 176 rectangle at 0, 0 of the SFPutFile dialog" if not own else "the application's own DLOG -3999 (200 x 100) wins",
     rect_put == ((0, 0, 100, 200) if own else (0, 0, 176, 348))),
    ("DLOG -4000 is the 348 x 162 rectangle at 0, 0 of the SFGetFile dialog", rect_get == (0, 0, 162, 348)),
    ("DLOG -3998 is not a resource", missing == 0),
    ("a second GetResource of DLOG -3999 gives the same handle", same == 0),
    ("Get1Resource of DLOG -3999 finds it only if the application has it itself", (get1_put != 0) == own),
    ("Get1Resource of PAT# 0 does not see the System resources", get1_pat == 0),
    ("GetResource of PAT# 0 does", get_pat != 0),
    ("and it is the list of 38 patterns", first >> 16 == 38),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $variant $core: System resources are after the application's file in the chain"
	else echo "FAIL: $variant $core: unexpected output"; od -An -tx1 "$OUT/${name}_$core.bin"; fail=1; fi
done
done
exit $fail
