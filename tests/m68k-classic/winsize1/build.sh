#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the windowed screen size fixture winsize1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with the
# bundle signature WSZ1 (a BNDL resource) and a SIZE resource that accepts suspend and resume events (so its windows are windows of the window
# system). Writes OUTDIR/winsize1 (the empty data fork) and OUTDIR/winsize1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: HOLD_PASSES (default 0), event-loop passes of 6 ticks after the checks; M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/winsize1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym HOLD_PASSES="${HOLD_PASSES:-0}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# BNDL: the owner WSZ1, ID 0, no types (Inside Macintosh volume III, Finder Interface); SIZE: acceptSuspendResumeEvents (0x4000), a 512 KB preferred
# and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/winsize1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"BNDL:128=hex:57535A31 0000 FFFF" "SIZE:-1=hex:40000008000000060000"
: > "$OUT/winsize1"
echo "fixture: $OUT/winsize1, $OUT/winsize1.rsrc"
