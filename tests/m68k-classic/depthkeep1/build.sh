#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the fixture depthkeep1: a pure 68k application in 68k assembly of our own that switches the depth of the screen (code1.s). Writes
# OUTDIR/depthkeep1 (the empty data fork) and OUTDIR/depthkeep1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh OUTDIR [CREATOR]   CREATOR is the owner of its bundle resource in hex (default 444B5031, 'DKP1'); "none": no bundle, so that
#                               the program has no creator code
#   environment: M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:?usage: build.sh OUTDIR [CREATOR]}
CREATOR=${2:-444B5031}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	src=$HERE/code$n.s
	[[ $n == 0 ]] && src=$HERE/../scrdepth1/code0.s
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE/../scrdepth1" -o "$OUT/code$n.o" "$src"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
res=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin")
# a bundle: its owner's signature, ID 0, no types (Inside Macintosh volume III, "Finder Interface")
[[ $CREATOR == none ]] || res+=("BNDL:128=hex:${CREATOR}0000FFFF")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/depthkeep1.rsrc" "${res[@]}"
: > "$OUT/depthkeep1"
echo "fixture: $OUT/depthkeep1, $OUT/depthkeep1.rsrc"
