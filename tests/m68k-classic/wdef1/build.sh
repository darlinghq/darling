#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the window definition fixture wdef1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with
# a window definition function ('WDEF' 128, wdef.s), a window resource that names it ('WIND' 128), the bundle signature WDF1 (a BNDL
# resource) and the SIZE resource that SIZE_FLAGS gives. Writes OUTDIR/wdef1 (the empty data fork) and OUTDIR/wdef1.rsrc (the resource
# fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS (four hex digits, the SIZE resource's flags word, default 0000); M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/wdef1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
FLAGS=${SIZE_FLAGS:-0000}
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in code0 code1 wdef; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/$n.o" "$HERE/$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$n.elf" "$OUT/$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$n.elf" "$OUT/$n.bin"
done
# BNDL: the owner WDF1, ID 0, no types (Inside Macintosh volume III, Finder Interface)
RES=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" WDEF:128:0x20="$OUT/wdef.bin" "BNDL:128=hex:57444631 0000 FFFF")
# WIND (Inside Macintosh volume I, Window Manager, "Formats of Resources for Windows"): the bounds (80, 80, 160, 288), the definition
# ID 128 * 16 + 5, not visible, no close box, refCon 0, the title "W"
RES+=("WIND:128=hex:00500050 00A00120 0805 0000 0000 00000000 0157")
# SIZE: the flags, a 512 KB preferred and a 384 KB minimum partition
RES+=("SIZE:-1=hex:${FLAGS}0008000000060000")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/wdef1.rsrc" "${RES[@]}"
: > "$OUT/wdef1"
echo "fixture: $OUT/wdef1, $OUT/wdef1.rsrc"
