#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the color table handle fixture ctab24: a pure 68k application (CODE resources) in 68k assembly of our own with a 'clut' resource 130
# of four entries (white, red, green, black). Writes OUTDIR/ctab24 (the empty data fork) and OUTDIR/ctab24.rsrc (the resource fork).
#   build.sh [OUTDIR] [32]   without 32, the SIZE resource does not say is32BitCompatible: 24-bit addressing on any model; with 32 it does
#   environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/ctab24}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# acceptSuspendResumeEvents (windows of the window system), with or without is32BitCompatible
FLAGS=4000
[[ ${2:-} == 32 ]] && FLAGS=4080
# ctSeed 130, ctFlags 0, ctSize 3, then value i and the color of each entry
CLUT=0000008200000003""0000FFFFFFFFFFFF""0001FFFF00000000""00020000FFFF0000""0003000000000000
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/ctab24.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${FLAGS}0008000000060000" "clut:130=hex:${CLUT}"
: > "$OUT/ctab24"
echo "fixture: $OUT/ctab24, $OUT/ctab24.rsrc"
