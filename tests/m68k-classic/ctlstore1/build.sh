#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the control storage fixture ctlstore1: a pure 68k application (CODE resources) in 68k assembly of our own, with a dialog
# ('DLOG' 128 and 'DITL' 128). Writes OUTDIR/ctlstore1 (the empty data fork) and OUTDIR/ctlstore1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/ctlstore1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in code0 code1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/$n.o" "$HERE/$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$n.elf" "$OUT/$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$n.elf" "$OUT/$n.bin"
done
RES=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin")
# DLOG: the bounds (60, 60, 160, 260), dBoxProc (1), visible, no close box, refCon 0x78, item list 128, no title. DITL: a button and an
# edit text of (10, 10, 26, 150)
RES+=("DLOG:128=hex:003C003C 00A00104 0001 0100 0000 00000078 0080 0000")
RES+=("DITL:128=hex:0001 00000000 00500014 0064005A 0402 4F4B 00000000 000A000A 001A0096 1004 54657874")
# SIZE: 32-bit compatible (the 68000 and the 68010 still run with 24-bit addressing), 512 KB preferred, 384 KB minimum
RES+=("SIZE:-1=hex:00800008000000060000")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/ctlstore1.rsrc" "${RES[@]}"
: > "$OUT/ctlstore1"
echo "fixture: $OUT/ctlstore1, $OUT/ctlstore1.rsrc"
