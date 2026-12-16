#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the window port fixture screenbits1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own. Writes
# OUTDIR/screenbits1 (the empty data fork) and OUTDIR/screenbits1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS, the SIZE flags word as 4 hex digits (default 0000: a 24-bit application on the classic
#                           screen; 4000 is acceptSuspendResumeEvents, so each window is a window of the window system); M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/screenbits1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE without the 32-bit-compatible flag (a 24-bit application), a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/screenbits1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${SIZE_FLAGS:-0000}0008000000060000"
: > "$OUT/screenbits1"
echo "fixture: $OUT/screenbits1, $OUT/screenbits1.rsrc"
