#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the window coordinates fixture (fixture_wincoords.h) through the installed LaunchCFMApp on both ppc cores and checks the 24 bytes it
# writes: a window whose content starts at global (100, 100) converts points between global and local coordinates with GlobalToLocal and
# LocalToGlobal, and the top left of the port's pixel map bounds is the negated global position (Inside Macintosh: Imaging With QuickDraw).
# Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), and a window system: pass its environment, for example
# DISPLAY=:93, or DARLING_APPKIT_BACKEND=wayland WAYLAND_DISPLAY=... XDG_RUNTIME_DIR=... for Wayland.
#
#   check_wincoords_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" wincoords "$OUT/wincoords.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/wincoords.pef" </dev/null > "$OUT/wincoords_$core.bin" 2> "$OUT/wincoords_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/wincoords_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/wincoords_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 24:
    print("expected 24 bytes, got %d" % len(d)); sys.exit(1)
def pt(i):
    v, h = struct.unpack(">hh", d[4 * i:4 * i + 4])
    return (v, h)
checks = [
    ("GlobalToLocal(v 130, h 150) is v 30, h 50", pt(0) == (30, 50)),
    ("LocalToGlobal(v 30, h 50) is v 130, h 150", pt(1) == (130, 150)),
    ("the top left of the pixel map bounds is the negated global position, -100, -100", pt(2) == (-100, -100)),
    ("the port rectangle starts at 0, 0", pt(3) == (0, 0)),
    ("GlobalToLocal of the content's top left is 0, 0", pt(4) == (0, 0)),
    ("LocalToGlobal of 0, 0 is the content's top left, 100, 100", pt(5) == (100, 100)),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
if bad:
    print([pt(i) for i in range(6)])
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: global and local coordinates of a window that is not at 0, 0"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/wincoords_$core.bin"; fail=1; fi
done
exit $fail
