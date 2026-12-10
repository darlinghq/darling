#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the run-loop fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, for the
# classic launcher's run loop. Writes OUTDIR/run2 (the empty data fork) and OUTDIR/run2.rsrc (the resource fork, the sidecar
# of the application's file that the launcher opens).
#
#   build.sh [OUTDIR]
#
# Environment: HOLD_PASSES (default 0), extra event-loop passes of 6 ticks after the checks so that the open window can be photographed;
# M68K_TC_PREFIX, the m68k-elf binutils (tools/m68k-toolchain/build.sh), default $HOME/opt/m68k-toolchain.
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/run2}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1 2; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym HOLD_PASSES="${HOLD_PASSES:-0}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE -1: the 32-bit-compatible flag, a 512 KB preferred and a 384 KB minimum partition (Processes, SIZE resource)
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/run2.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	CODE:2:0x20="$OUT/code2.bin" "SIZE:-1=hex:00800008000000060000"
: > "$OUT/run2"
echo "fixture: $OUT/run2, $OUT/run2.rsrc"
