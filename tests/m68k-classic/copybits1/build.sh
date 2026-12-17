#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the CopyBits fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own that calls
# them the way Inside Macintosh: Imaging With QuickDraw (Color Window Manager) describes.
# Writes OUTDIR/copybits1 (the empty data fork) and OUTDIR/copybits1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: VARIANTS (4: the ways to name the bitmaps that run; 3 leaves out the copy to qd.screenBits), USE_PICT (1: the worlds are painted by drawing a 16-bit direct PICT instead of painting rectangles), SCREEN_DEPTH, the depth the program sets the screen to (default 8); M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); SIZE_FLAGS, the flags word of the SIZE
#                           resource in hex (default 0080: is32BitCompatible; 4000 gives the application 24-bit addressing)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/copybits1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional --defsym SCREEN_DEPTH="${SCREEN_DEPTH:-8}" --defsym USE_PICT="${USE_PICT:-0}" --defsym VARIANTS="${VARIANTS:-4}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
python3 -B -I "$HERE/mkpict.py" "$OUT/pict128.bin"
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/copybits1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" PICT:128="$OUT/pict128.bin" \
	"SIZE:-1=hex:${SIZE_FLAGS:-0080}00080000""00060000"
: > "$OUT/copybits1"
echo "fixture: $OUT/copybits1, $OUT/copybits1.rsrc"
