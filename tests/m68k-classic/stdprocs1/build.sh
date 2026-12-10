#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the bottleneck procedures fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with a dialog
# ('DLOG' 128 and 'DITL' 128: one user item) and a push button control ('CNTL' 128).
# Writes OUTDIR/stdprocs1 (the empty data fork) and OUTDIR/stdprocs1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/stdprocs1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# The dialog and control resources as Inside Macintosh: Macintosh Toolbox Essentials ("Dialog Manager", "Control Manager") lays them out: a
# dialog with one user item, and a push button control
mapfile -t RES < <(python3 -B -I - <<'PY2'
import struct
def p(s): return bytes([len(s)]) + s.encode("mac_roman")
ditl = struct.pack(">h", 0) + struct.pack(">I4hBB", 0, 20, 20, 60, 100, 0, 0)
dlog = struct.pack(">4hhBBBBih", 60, 60, 260, 360, 1, 1, 0, 0, 0, 0, 128) + p("")
cntl = struct.pack(">4hhBBhhhi", 80, 20, 100, 120, 0, 1, 0, 10, 0, 1, 0) + p("Go")
for spec, d in (("DITL:128", ditl), ("DLOG:128", dlog), ("CNTL:128", cntl)):
    print("%s=hex:%s" % (spec, d.hex()))
PY2
)
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/stdprocs1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00800008000000060000" "${RES[@]}"
: > "$OUT/stdprocs1"
echo "fixture: $OUT/stdprocs1, $OUT/stdprocs1.rsrc"
