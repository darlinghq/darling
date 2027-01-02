#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
# Builds the font menu fixture: a pure 68k application (CODE resources) in 68k assembly of our own that fills a menu with AddResMenu and asks for a font.
# It has two font families of its own: 'FOND' 3000 "Fixture Own", and 'FONT' 25600 (family 200, size 0) "Fixture Old", the older kind.
# Writes OUTDIR/fontlist1 (the empty data fork) and OUTDIR/fontlist1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); FONT_NAME, the font it asks for
#                           (default Times); SIZE_FLAGS, the flags word of the SIZE resource in hex (default 0080: is32BitCompatible)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/fontlist1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
NAME=$(python3 -I -c 'import sys; n = sys.argv[1].encode("mac_roman"); print((bytes([len(n)]) + n).hex())' "${FONT_NAME:-Times}")
# a font family record (Inside Macintosh: Text, "The Font Family Resource") with an empty association table
FOND=0000$(printf %04x 3000)$(printf '00%.0s' {1..48})FFFF
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/fontlist1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" "STR :128=hex:$NAME" \
	"FOND:3000::Fixture Own=hex:$FOND" "FONT:25600::Fixture Old=hex:" "SIZE:-1=hex:${SIZE_FLAGS:-0080}00080000""00060000"
: > "$OUT/fontlist1"
echo "fixture: $OUT/fontlist1, $OUT/fontlist1.rsrc"
