#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the PowerPC routines and clock fixture: a classic 68k application (CODE resources, 68k assembly of our own, 32-bit clean) whose data fork
# holds, after DATA_OFFSET bytes of text, a PowerPC PEF container that gen_pef.py assembles by hand. Writes OUTDIR/mmppc3 (the data fork) and
# OUTDIR/mmppc3.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]
#   environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/mmppc3}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/mmppc3.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00800008000000060000"
python3 -B -I "$HERE/gen_pef.py" "$OUT/mmppc3"
echo "fixture: $OUT/mmppc3, $OUT/mmppc3.rsrc"
