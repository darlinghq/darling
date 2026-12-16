#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the window definition fixture (fixture_wdef.h) through the installed LaunchCFMApp on both ppc cores (the interpreter and the JIT) and
# checks the 80 bytes it writes: a PowerPC application makes a window whose definition ID names a 'WDEF' resource of its own, which is 68K
# code (tests/ppc-cfm/wdef1/wdef.s, assembled here and put into the application's sidecar resource file); the window is made, shown and
# disposed of, and the definition function, called by the Window Manager through Mixed Mode, counts what it was asked in its resource,
# which the application reads back with GetResource. Needs a Darling with DARLING_PPC, the `darling` command on PATH (DPREFIX set), a window
# system (pass its environment, for example DISPLAY=:93) and the m68k-elf binutils (M68K_TC_PREFIX, default $HOME/opt/m68k-toolchain).
#
#   check_wdef_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
HERE=$(dirname "$(realpath "$0")")
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
mkdir -p "$OUT"
"$MAKE" wdef "$OUT/wdef.pef"
"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE/../m68k-classic/cdef1" -o "$OUT/wdef.o" "$HERE/wdef1/wdef.s"
"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/wdef.elf" "$OUT/wdef.o"
"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/wdef.elf" "$OUT/wdef.bin"
python3 -I - "$OUT/wdef.bin" "$OUT/wdef.r" <<'PY'
import sys
code = open(sys.argv[1], "rb").read()
lines = ["    $\"" + code[i:i + 16].hex(" ").upper() + "\"" for i in range(0, len(code), 16)]
open(sys.argv[2], "w").write("data 'WDEF' (128) {\n" + "\n".join(lines) + "\n};\n")
PY
python3 -I "$HERE/../../src/frameworks/Carbon/Classic/resources/rsrc_compile.py" "$OUT/wdef.pef.rsrc" "$OUT/wdef.r"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/wdef.pef" </dev/null > "$OUT/wdef_$core.bin" 2> "$OUT/wdef_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/wdef_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/wdef_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 80:
    print("expected 80 bytes, got %d" % len(d)); sys.exit(1)
w = struct.unpack(">20I", d)
init, var_code, draws, _, _, calcs, disposes = struct.unpack(">7H", d[56:70])
checks = [
    ("NewCWindow gave a window for the definition ID of the application's 'WDEF' 128", w[0] != 0),
    ("GetResource('WDEF', 128) found the resource the definition function runs from", w[1] != 0 and w[2] != 0),
    ("one wNew with variation code 3", (init, var_code) == (1, 3)),
    ("wCalcRgns at least once", calcs >= 1),
    ("wDraw at least once (ShowWindow)", draws >= 1),
    ("one wDispose (DisposeWindow)", disposes == 1),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: a 68K 'WDEF' makes, draws and disposes of a PowerPC application's window"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/wdef_$core.bin"; fail=1; fi
done
exit $fail
