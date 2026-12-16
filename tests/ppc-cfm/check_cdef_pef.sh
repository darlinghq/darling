#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the control definition fixture (fixture_cdef.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and the JIT) and
# checks the 80 bytes it writes: a PowerPC application makes a control whose definition ID names a 'CDEF' resource of its own, which is 68K code
# (tests/m68k-classic/cdef1/cdef.s, assembled here and put into the application's sidecar resource file), reads the control record through the
# ControlHandle, finds, tests, changes, highlights and disposes of the control, and the definition function, called by the Control Manager
# through Mixed Mode, counts what it was asked. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), a window system
# (pass its environment, for example DISPLAY=:93) and the m68k-elf binutils (M68K_TC_PREFIX, default $HOME/opt/m68k-toolchain).
#
#   check_cdef_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
HERE=$(dirname "$(realpath "$0")")
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
CDEF_SRC=${CDEF_SRC:-$HERE/../m68k-classic/cdef1/cdef.s}
CDEF_WHAT=${CDEF_WHAT:-"a 68K 'CDEF' draws and hit tests a PowerPC application's control"}
mkdir -p "$OUT"
"$MAKE" cdef "$OUT/cdef.pef"
"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym NO_PORT=1 -I "$HERE/../m68k-classic/cdef1" -o "$OUT/cdef.o" "$CDEF_SRC"
"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/cdef.elf" "$OUT/cdef.o"
"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/cdef.elf" "$OUT/cdef.bin"
python3 -I - "$OUT/cdef.bin" "$OUT/cdef.r" <<'PY'
import sys
code = open(sys.argv[1], "rb").read()
lines = ["    $\"" + code[i:i + 16].hex(" ").upper() + "\"" for i in range(0, len(code), 16)]
open(sys.argv[2], "w").write("data 'CDEF' (128) {\n" + "\n".join(lines) + "\n};\n")
PY
python3 -I "$HERE/../../src/frameworks/Carbon/Classic/resources/rsrc_compile.py" "$OUT/cdef.pef.rsrc" "$OUT/cdef.r"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/cdef.pef" </dev/null > "$OUT/cdef_$core.bin" 2> "$OUT/cdef_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/cdef_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/cdef_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 80:
    print("expected 80 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">20I", d)
top, left, bottom, right = w[3] >> 16, w[3] & 0xFFFF, w[4] >> 16, w[4] & 0xFFFF
vis, hilite, value = w[5] >> 24, (w[5] >> 16) & 0xFF, w[5] & 0xFFFF
vmin, vmax = w[6] >> 16, w[6] & 0xFFFF
init, var_code, draws, draw_hilite, draw_value, tests, disposes = struct.unpack(">7H", d[56:70])
checks = [
    ("NewControl gave a control for the definition ID of the application's 'CDEF' 128", w[1] != 0),
    ("the control is a handle: the master pointer is a pointer", w[2] != 0),
    ("contrlRect is the rectangle of NewControl", (top, left, bottom, right) == (10, 10, 40, 90)),
    ("contrlVis is set and contrlHilite is 0", vis != 0 and hilite == 0),
    ("contrlValue, contrlMin, contrlMax are 7, 3, 9", (value, vmin, vmax) == (7, 3, 9)),
    ("contrlRfCon is the reference constant", w[7] != 0),
    ("contrlData is what initCntl stored into the record", w[8] == 0x00ABC124),
    ("FindControl in the control gives part 5, which testCntl answered", w[9] & 0xFFFF == 5),
    ("FindControl outside gives 0", w[10] & 0xFFFF == 0),
    ("TestControl gives 5", w[11] & 0xFFFF == 5),
    ("GetControlValue is 8 after SetControlValue(8), and so is contrlValue", w[12] & 0xFFFF == 8 and w[13] & 0xFFFF == 8),
    ("one initCntl with variation code 3", (init, var_code) == (1, 3)),
    ("drawCntl at least 3 times (NewControl, SetControlValue, HiliteControl)", draws >= 3),
    ("contrlHilite 5 and contrlValue 8 at the last drawCntl", (draw_hilite, draw_value) == (5, 8)),
    ("testCntl at least twice (FindControl, TestControl)", tests >= 2),
    ("one dispCntl", disposes == 1),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: $CDEF_WHAT"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/cdef_$core.bin"; fail=1; fi
done
exit $fail
