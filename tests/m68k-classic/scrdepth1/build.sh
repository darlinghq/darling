#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the screen depth fixture scrdepth1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own. Writes
# OUTDIR/scrdepth1 (the empty data fork) and OUTDIR/scrdepth1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh OUTDIR [RESOURCES]   RESOURCES says what else the resource file holds, words separated by commas:
#                                  size      a SIZE resource (flags 0000: the classic screen, 24-bit)
#                                  ppat      a pixel pattern (a resource type of Color QuickDraw's time)
#                                  pict2     a PICT in the version 2 format
#                                  pict1     a PICT in the version 1 format
#                                  bndl      a bundle whose owner is 'SDP1' (the creator code the settings per program use)
#   environment: M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:?usage: build.sh OUTDIR [RESOURCES]}
WHAT=,${2:-},
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
res=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin")
# SIZE: flags 0000, a 512 KB preferred and a 384 KB minimum partition
[[ $WHAT == *,size,* ]] && res+=("SIZE:-1=hex:00000008000000060000")
# a pixel pattern: type 1 (a full-colour pattern), the offsets of its pixel map and data, then an 8x8 1-bit pattern (Imaging With QuickDraw,
# "Color QuickDraw", PixPat); only its type counts here
[[ $WHAT == *,ppat,* ]] && res+=("ppat:128=hex:000100000000000000000000AA55AA55AA55AA55")
# a picture of 16x16 in the version 2 format: the size, the frame, the version opcode $0011 with version $02FF, the header opcode $0C00 with its
# 24 bytes, the end opcode $00FF (Imaging With QuickDraw, "Pictures", appendix A)
[[ $WHAT == *,pict2,* ]] && res+=("PICT:128=hex:00000000000000100010001102FF0C00FFFE0000004800000048000000000000001000100000000000FF")
# the same picture in the version 1 format: the version opcode $11 with version $01, the end opcode $FF
[[ $WHAT == *,pict1,* ]] && res+=("PICT:128=hex:000000000000001000101101FF")
# a bundle: its owner's signature, ID 0, no types (Inside Macintosh volume III, "Finder Interface")
[[ $WHAT == *,bndl,* ]] && res+=("BNDL:128=hex:534450310000FFFF")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/scrdepth1.rsrc" "${res[@]}"
: > "$OUT/scrdepth1"
echo "fixture: $OUT/scrdepth1, $OUT/scrdepth1.rsrc"
