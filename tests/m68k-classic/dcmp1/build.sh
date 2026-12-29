#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the dcmp1 fixture: a pure 68k application whose CODE 2 and resources are stored compressed, with its own 'dcmp' resources. Writes
# OUTDIR/dcmp1 (the empty data fork) and OUTDIR/dcmp1.rsrc.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/dcmp1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for name in code0 code1 code2 dcmp8 dcmp9; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/$name.o" "$HERE/$name.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$name.elf" "$OUT/$name.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$name.elf" "$OUT/$name.bin"
done
python3 -B -I "$HERE/pack.py" "$OUT"
# 0x01: the compressed attribute. SIZE -1: 32-bit clean
stress=()
for ((i = 1000; i < 1400; i++)); do stress+=("TEST:$i:0x01=$OUT/stress"); done
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/dcmp1.rsrc" "${stress[@]}" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	CODE:2:0x01="$OUT/code2z" dcmp:128="$OUT/dcmp8.bin" dcmp:129="$OUT/dcmp9.bin" TEST:128:0x01="$OUT/test128" TEST:129:0x01="$OUT/test129" \
	TEST:130:0x01="$OUT/test130" TEST:131:0x01="$OUT/test131" TEST:132:0x01="$OUT/test132" TEST:133:0x01="$OUT/test133" dcmp:130:0x01="$OUT/dcmp130z" "SIZE:-1=hex:${SIZE_FLAGS:-4080}00080000""00060000"
: > "$OUT/dcmp1"
echo "fixture: $OUT/dcmp1, $OUT/dcmp1.rsrc"
