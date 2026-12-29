#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the movie controller fixture qtplay1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, and the two movies it plays. Writes
# OUTDIR/qtplay1 (the empty data fork), OUTDIR/qtplay1.rsrc (the resource fork, the sidecar the launcher opens) and OUTDIR/qtplay1.mov.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/qtplay1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE with the suspend-and-resume and 32-bit-compatible flags (a windowed program), 512 KB and 384 KB partitions, and a color table, so that its screen is in colour
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/qtplay1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:40800008000000060000" "clut:128=hex:00000000000000000000000000000000"
: > "$OUT/qtplay1"
python3 -B -I "$HERE/make_movie.py" "$OUT/qtplay1.rle.mov" rle
python3 -B -I "$HERE/make_movie.py" "$OUT/qtplay1.cvid.mov" cvid
echo "fixture: $OUT/qtplay1, $OUT/qtplay1.rsrc, $OUT/qtplay1.rle.mov, $OUT/qtplay1.cvid.mov"
