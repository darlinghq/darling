#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the 24-bit heap fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with a SIZE
# resource that does not say is32BitCompatible (so it runs with 24-bit addressing on any model) and a 'TEST' resource. Writes OUTDIR/mem24
# (the empty data fork) and OUTDIR/mem24.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/mem24}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE -1: no 32-bit-compatible flag, a 512 KB preferred and a 384 KB minimum partition (Toolbox Essentials, The Size Resource)
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/mem24.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00000008000000060000" "TEST:128=hex:5253524300010203" "TEST:129=hex:0001"
: > "$OUT/mem24"
echo "fixture: $OUT/mem24, $OUT/mem24.rsrc"
