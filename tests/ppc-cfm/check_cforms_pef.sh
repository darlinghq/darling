#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
# Runs the fixture of the C forms of Toolbox calls (fixture_cforms.h) through the installed LaunchCFMApp on both ppc cores. Needs a Darling with DARLING_PPC, the
# `darling` command on PATH (DPREFIX set), and a window system, whose environment is passed as for check_winlist_pef.sh.
#
#   check_cforms_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
	echo "SKIP: no window system"; exit 77
fi
mkdir -p "$OUT/app"
"$MAKE" cforms "$OUT/app/cforms.pef"
"$MAKE" cforms-files "$OUT/app/cforms-files.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/cforms.pef" </dev/null > "$OUT/cforms_$core.bin" 2> "$OUT/cforms_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/cforms_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/cforms_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
CALLS = 38
if len(d) != 1792 + 4 * CALLS:
    print("FAIL: length", len(d)); sys.exit(1)
r = struct.unpack_from(">%dI" % CALLS, d, 1792)
def pstr(at): return d[at + 1:at + 1 + d[at]]
def cstr(at): return d[at:d.index(0, at)]
def check(what, got, want):
    if got != want:
        print("FAIL:", what, got, "expected", want); bad.append(what)
bad = []
check("getfnum", d[256:258], d[1558:1560])
check("getfontname", cstr(700), pstr(1560))  # the name of the font that is there for Monaco
check("getfontname gives a name", cstr(700) != b"", True)
check("equalpt", (r[8] & 255, r[9] & 255), (0, 1))
check("addpt", struct.unpack_from(">2h", d, 224), (105, 207))
check("pt2rect", struct.unpack_from(">4h", d, 228), (5, 3, 20, 7))
check("ptinrect", r[12] & 255, 0)  # a point on the right edge is outside
check("getmenuitemtext", cstr(956), b"Two")
check("setmenuitemtext", pstr(1212), b"Uno")
check("newdialog", pstr(1272), b"Title")
check("getdialogitemtext", cstr(1252), b"some text")
check("newcontrol", r[26], 0x1234567)
check("getcontroltitle", cstr(1232), b"Title")
check("a string of 300 bytes", cstr(1292), b"x" * 255)
check("stringwidth", r[31] & 0xFFFF, r[32] & 0xFFFF)
check("stringwidth is not 0", r[31] & 0xFFFF != 0, True)
check("LMGetDrvQHdr", (r[34], r[33] != 0), (r[33], True))
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the C forms of Toolbox calls"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/cforms-files.pef" </dev/null > "$OUT/files_$core.bin" 2> "$OUT/files_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/files_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/files_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
CALLS = 21
if len(d) != 1792 + 4 * CALLS:
    print("FAIL: length", len(d)); sys.exit(1)
r = struct.unpack_from(">%dI" % CALLS, d, 1792)
def short(v): return (v & 0xFFFF ^ 0x8000) - 0x8000
def pstr(at): return d[at + 1:at + 1 + d[at]]
def cstr(at): return d[at:d.index(0, at)]
def check(what, got, want):
    if got != want:
        print("FAIL:", what, got, "expected", want); bad.append(what)
bad = []
check("getvol", (short(r[0]), cstr(0) != b""), (0, True))
check("getvinfo", (short(r[1]), cstr(160), d[66] >> 7), (0, cstr(0), 1))  # a volume reference number is negative
check("setvol", short(r[2]), 0)
check("numtostring", cstr(140), b"-42")
check("stringtonum", struct.unpack_from(">i", d, 72)[0], 77)
check("relstring", short(r[5]), -1)
check("equalstring", r[6] & 255, 1)
check("iucompstring", short(r[7]), 1)
check("iudatestring", (cstr(256), cstr(256) != b""), (pstr(512), True))
check("openrf of a volume that is not there", short(r[10]) != 0, True)
check("LMGetDAStrings", (r[12] != 0, r[13]), (True, 5))
check("LMSetDAStrings", (pstr(120), r[17]), (b"a note", r[14]))
check("the handle of a string stays", r[18], r[12])
check("eject of a volume that is not there", short(r[20]) != 0, True)
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the C forms of File Manager and text calls, and DAStrings"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail
