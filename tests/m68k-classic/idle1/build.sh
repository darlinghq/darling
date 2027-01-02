#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the idle fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own. Writes
# OUTDIR/idle1 (the empty data fork) and OUTDIR/idle1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: PASSES (default 40) and SLEEP_TICKS (default 30) of the event loop, POLLS (default 0) calls of
#                           GetMouse, PtInRect, FrontWindow and SetCursor before each WaitNextEvent; M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/idle1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym PASSES="${PASSES:-40}" --defsym SLEEP_TICKS="${SLEEP_TICKS:-30}" --defsym POLLS="${POLLS:-0}" \
		-I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE -1: the 32-bit-compatible flag, a 512 KB preferred and a 384 KB minimum partition (no acceptSuspendResumeEvents: the
# program has the screen of its own, which the launcher shows in one window)
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/idle1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00800008000000060000"
: > "$OUT/idle1"
echo "fixture: $OUT/idle1, $OUT/idle1.rsrc"
