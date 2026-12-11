#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the window definition drawing fixture wdef2: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own,
# with a window definition function ('WDEF' 128, wdef.s) that draws a frame, the bundle signature WDF2 (a BNDL resource) and the SIZE
# resource that SIZE_FLAGS gives. Writes OUTDIR/wdef2 (the empty data fork) and OUTDIR/wdef2.rsrc (the resource fork, the sidecar the
# launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS (four hex digits, the SIZE resource's flags word, default 0000), HOLD_PASSES (default
#                           0), event-loop passes of 6 ticks in which the mouse part waits for a mouse-down; M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/wdef2}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
FLAGS=${SIZE_FLAGS:-0000}
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in code0 code1 wdef; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym HOLD_PASSES="${HOLD_PASSES:-0}" -I "$HERE" -o "$OUT/$n.o" "$HERE/$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$n.elf" "$OUT/$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$n.elf" "$OUT/$n.bin"
done
# BNDL: the owner WDF2, ID 0, no types (Inside Macintosh volume III, Finder Interface)
RES=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" WDEF:128:0x20="$OUT/wdef.bin" "BNDL:128=hex:57444632 0000 FFFF")
# SIZE: the flags (by default with the 32-bit-compatible flag), a 512 KB preferred and a 384 KB minimum partition
RES+=("SIZE:-1=hex:${FLAGS}0008000000060000")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/wdef2.rsrc" "${RES[@]}"
: > "$OUT/wdef2"
echo "fixture: $OUT/wdef2, $OUT/wdef2.rsrc"
