#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the video driver fixture vdrv1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own. Writes
# OUTDIR/vdrv1 (the empty data fork) and OUTDIR/vdrv1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: WINDOWED (set: the program shares the screen and has a window), M68K_TC_PREFIX (the m68k-elf binutils, default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/vdrv1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional ${WINDOWED:+--defsym WINDOWED=1} -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# SIZE: is32BitCompatible (bit 7) and no acceptSuspendResumeEvents (so the classic screen), a 512 KB preferred and a 384 KB minimum partition;
# with WINDOWED=1 acceptSuspendResumeEvents (bit 14), so that the program's window is a window of the window system
SIZE_HI=${WINDOWED:+40}
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/vdrv1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${SIZE_HI:-00}800008000000060000"
: > "$OUT/vdrv1"
echo "fixture: $OUT/vdrv1, $OUT/vdrv1.rsrc"
