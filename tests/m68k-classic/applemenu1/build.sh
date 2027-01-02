#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the classic Apple menu fixture applemenu1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with the
# bundle signature APM1 (a BNDL resource) and the SIZE resource that SIZE_FLAGS gives. Writes OUTDIR/applemenu1 (the empty data fork) and
# OUTDIR/applemenu1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS (four hex digits, the SIZE resource's flags word, default 0000; "none" for no SIZE
#                           resource), FILE_ID (the ID of the File menu, default 128); M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/applemenu1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
FLAGS=${SIZE_FLAGS:-0000}
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym FILE_ID="${FILE_ID:-128}" --defsym WIN_PROC="${WIN_PROC:-2}" --defsym WIN_TOP="${WIN_TOP:-0}" --defsym WIN_LEFT="${WIN_LEFT:-0}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# BNDL: the owner APM1, ID 0, no types (Inside Macintosh volume III, Finder Interface)
RES=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" "BNDL:128=hex:41504D31 0000 FFFF")
# SIZE: the flags (without the 32-bit-compatible flag: a 24-bit application), a 512 KB preferred and a 384 KB minimum partition
[[ $FLAGS == none ]] || RES+=("SIZE:-1=hex:${FLAGS}0008000000060000")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/applemenu1.rsrc" "${RES[@]}"
: > "$OUT/applemenu1"
echo "fixture: $OUT/applemenu1, $OUT/applemenu1.rsrc"
