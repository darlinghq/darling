#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the menu definition fixture mdef1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with a
# menu definition procedure ('MDEF' 128, mdef.s), a menu resource that names it ('MENU' 129), the bundle signature MDF1 (a BNDL resource)
# and the SIZE resource that SIZE_FLAGS gives. Writes OUTDIR/mdef1 (the empty data fork) and OUTDIR/mdef1.rsrc (the resource fork, the
# sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS (four hex digits, the SIZE resource's flags word, default 0000); HOLD_PASSES (the
#                           passes that wait for a click in the menu bar, default 0); DISABLE_MENU (set: the menu is disabled);
#                           M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/mdef1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
FLAGS=${SIZE_FLAGS:-0000}
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in code0 code1 mdef; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional --defsym HOLD_PASSES="${HOLD_PASSES:-0}" ${DISABLE_MENU:+--defsym DISABLE_MENU=1} -I "$HERE" -o "$OUT/$n.o" "$HERE/$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$n.elf" "$OUT/$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$n.elf" "$OUT/$n.bin"
done
# BNDL: the owner MDF1, ID 0, no types (Inside Macintosh volume III, Finder Interface)
RES=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" MDEF:128:0x20="$OUT/mdef.bin" "BNDL:128=hex:4D444631 0000 FFFF")
# MENU (Inside Macintosh volume I, Menu Manager, "Formats of Resources for Menus"): the ID 129, width and height 0, the definition
# procedure 'MDEF' 128 (and a filler word), every item enabled, the title "M", no items
RES+=("MENU:129=hex:0081 0000 0000 0080 0000 FFFFFFFF 014D 00")
# SIZE: the flags, a 512 KB preferred and a 384 KB minimum partition
RES+=("SIZE:-1=hex:${FLAGS}0008000000060000")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/mdef1.rsrc" "${RES[@]}"
: > "$OUT/mdef1"
echo "fixture: $OUT/mdef1, $OUT/mdef1.rsrc"
