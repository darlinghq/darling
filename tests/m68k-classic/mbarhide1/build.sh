#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the menu bar fixture mbarhide1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own. Writes
# OUTDIR/mbarhide1 (the empty data fork) and OUTDIR/mbarhide1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX; SIZE_FLAGS, the SIZE flags word as 4 hex digits (default 0080, a 32-bit
#                           application on the classic screen; 4080 adds acceptSuspendResumeEvents: the windows of the window system)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/mbarhide1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE: a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/mbarhide1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${SIZE_FLAGS:-0080}0008000000060000"
: > "$OUT/mbarhide1"
echo "fixture: $OUT/mbarhide1, $OUT/mbarhide1.rsrc"
