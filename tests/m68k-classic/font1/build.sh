#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the bitmap font fixture font1: a pure 68k application (CODE resources and a FONT resource of its own, no PowerPC code) in 68k assembly of our own. Writes
# OUTDIR/font1 (the empty data fork) and OUTDIR/font1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: HOLD_PASSES (default 0), event-loop passes of 6 ticks after the checks; M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/font1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym HOLD_PASSES="${HOLD_PASSES:-0}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# FONT 25609 is family 200, size 9 (128 * 200 + 9): a font of three glyphs (A, B, C) of our own; as in the fonts of old applications,
# its offset and width table stops after the missing glyph.
# SIZE without the 32-bit-compatible flag (a 24-bit application), a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/font1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00000008000000060000" \
	"FONT:25609=hex:90000041004300040000FFFF00040004000E00030001000100015BE0B6A0FAA0BFE00000000300060008000B0004000401030004"
: > "$OUT/font1"
echo "fixture: $OUT/font1, $OUT/font1.rsrc"
