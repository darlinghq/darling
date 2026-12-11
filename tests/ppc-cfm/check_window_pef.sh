#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Runs the window fixture (fixture_window.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and the JIT)
# and checks the 64 bytes it writes: the application uses the WindowPtr of NewCWindow as a GrafPtr (SetPort, GetGWorldPixMap) and
# reads the fields of the WindowRecord and WindowList from memory, as a classic program does. Needs a Darling with DARLING_PPC, the
# `darling` command on PATH (DPREFIX set), and a window system: pass its environment, for example DISPLAY=:93.
#
#   check_window_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" window "$OUT/window.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/window.pef" </dev/null > "$OUT/window_$core.bin" 2> "$OUT/window_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/window_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/window_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 64:
    print("expected 64 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">16I", d)
rgb = struct.unpack(">3H", d[52:58])
checks = [
    ("NewCWindow gave a pointer", w[0] != 0),
    ("GetGWorldPixMap(window) gave a handle with a master pointer and a base address", w[1] != 0 and w[2] != 0 and w[3] != 0),
    ("portRect is 0, 0, 200, 400 (the CGrafPort fields are at the start of the window)", w[4] == 0 and w[5] == (200 << 16 | 400)),
    ("windowKind is userKind", w[6] == 8),
    ("visible", (w[7] >> 8) == 1),
    ("goAwayFlag", (w[8] >> 8) == 1),
    ("titleHandle is a handle", w[9] != 0),
    ("the title is a pascal string", d[60:64] == b"\x06Win"),
    ("refCon", w[10] == 0x1234),
    ("FrontWindow is the WindowPtr", w[11] == w[0]),
    ("WindowList in low memory is the WindowPtr", w[12] == w[0]),
    ("the pixel written at the local (0, 0) through baseAddr, rowBytes and bounds is red for QuickDraw", rgb == (0xFFFF, 0, 0)),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the WindowPtr is a GrafPtr and a WindowRecord"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/window_$core.bin"; fail=1; fi
done
exit $fail
