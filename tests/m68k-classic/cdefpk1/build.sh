#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the packed-CDEF fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own that makes a control whose definition function the resource file keeps packed (a bit-flipped CDEF that its own check-load routine unpacks).
# Writes OUTDIR/cdefpk1 (the empty data fork) and OUTDIR/cdefpk1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); SIZE_FLAGS, the flags word of the SIZE
#                           resource in hex (default 0080: is32BitCompatible; 4000 gives the application 24-bit addressing)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/cdefpk1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1 cdef; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# the resource file keeps the control definition packed: every bit of it flipped
python3 -B -I -c 'import sys; open(sys.argv[2], "wb").write(bytes(b ^ 255 for b in open(sys.argv[1], "rb").read()))' "$OUT/codecdef.bin" "$OUT/codecdef.packed"
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/cdefpk1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" CDEF:120="$OUT/codecdef.packed" \
	"SIZE:-1=hex:${SIZE_FLAGS:-0080}00080000""00060000"
: > "$OUT/cdefpk1"
echo "fixture: $OUT/cdefpk1, $OUT/cdefpk1.rsrc"
