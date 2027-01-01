#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the list definition fixture (fixture_ldef.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and the JIT) and checks
# the 48 bytes it writes: a PowerPC application makes a list with LNew whose theProc names an 'LDEF' resource of its own, which is 68K code
# (ldef_count.s, assembled here and put into the application's sidecar resource file), adds a row, sets a cell and disposes of the list, and the
# definition function, called by the List Manager through Mixed Mode, counts what it was asked. Needs a Darling with DARLING_PPC, the `darling`
# command on PATH (DPREFIX set), a window system (pass its environment, for example DISPLAY=:93) and the m68k-elf binutils (M68K_TC_PREFIX,
# default $HOME/opt/m68k-toolchain).
#
#   check_ldef_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
HERE=$(dirname "$(realpath "$0")")
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
mkdir -p "$OUT"
"$MAKE" ldef "$OUT/ldef.pef"
"$TC/m68k-elf-as" -m68030 --register-prefix-optional -o "$OUT/ldef.o" "$HERE/ldef_count.s"
"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/ldef.elf" "$OUT/ldef.o"
"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/ldef.elf" "$OUT/ldef.bin"
python3 -I - "$OUT/ldef.bin" "$OUT/ldef.r" <<'PY'
import sys
code = open(sys.argv[1], "rb").read()
lines = ["    $\"" + code[i:i + 16].hex(" ").upper() + "\"" for i in range(0, len(code), 16)]
open(sys.argv[2], "w").write("data 'LDEF' (128) {\n" + "\n".join(lines) + "\n};\n")
PY
python3 -I "$HERE/../../src/frameworks/Carbon/Classic/resources/rsrc_compile.py" "$OUT/ldef.pef.rsrc" "$OUT/ldef.r"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/ldef.pef" </dev/null > "$OUT/ldef_$core.bin" 2> "$OUT/ldef_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/ldef_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/ldef_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 48:
    print("expected 48 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">12I", d)
top, left, bottom, right = struct.unpack(">4h", d[40:48])
init, draws, closes, others = struct.unpack(">4H", d[28:36])
checks = [
    ("LNew gave a list for theProc 128, the application's 'LDEF' resource", w[1] != 0),
    ("rView of the list record is the view of LNew", w[2] == (10 << 16 | 10) and w[3] == (90 << 16 | 160)),
    ("LAddRow(1, 0) gave row 0", w[4] & 0xFFFF == 0),
    ("dataBounds is 0, 0 to 1, 1 after LAddRow", w[5] == (1 << 16 | 1)),
    ("GetResource('LDEF', 128) gave the resource", w[6] != 0),
    ("one lInitMsg, which came with the list LNew gave", init == 1 and w[9] == w[1]),
    ("at least one lDrawMsg (LSetCell of a visible cell in a drawn list)", draws >= 1),
    ("one lCloseMsg (LDispose)", closes == 1),
    ("the first lDrawMsg had the rectangle of the cell (0, 0): the top left of the view, as wide as it", (top, left, right) == (10, 10, 160)
        and bottom > top),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: a 68K 'LDEF' draws a PowerPC application's list"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/ldef_$core.bin"; fail=1; fi
done
exit $fail
