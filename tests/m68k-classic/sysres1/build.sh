#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the System resources fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own that reads
# resources with GetResource and Get1Resource. Writes OUTDIR/sysres1 (the empty data fork) and OUTDIR/sysres1.rsrc (the resource fork, the
# sidecar the launcher opens). With OWN_DLOG=1 the application has a DLOG -3999 of its own (rectangle 0, 0, 100, 200).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/sysres1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
extra=()
if [[ ${OWN_DLOG:-0} = 1 ]]; then
	# top 0, left 0, bottom 100, right 200, dBoxProc, visible, no close box, refCon 0, DITL -3999, empty title
	extra=("DLOG:-3999=hex:00000000006400C80001010000000000000000F0610000")
fi
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/sysres1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00800008000000060000" "${extra[@]}"
: > "$OUT/sysres1"
echo "fixture: $OUT/sysres1, $OUT/sysres1.rsrc"
