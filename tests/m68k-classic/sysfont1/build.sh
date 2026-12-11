#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the system font fixture sysfont1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with
# the bundle signature SYF1 (a BNDL resource) and a SIZE resource without acceptSuspendResumeEvents, so that it runs on the classic
# screen. Writes OUTDIR/sysfont1 (the empty data fork) and OUTDIR/sysfont1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/sysfont1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# BNDL: the owner SYF1, ID 0, no types (Inside Macintosh volume III, Finder Interface); SIZE: no flags (a 24-bit application without
# acceptSuspendResumeEvents), a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/sysfont1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"BNDL:128=hex:53594631 0000 FFFF" "SIZE:-1=hex:00000008000000060000"
: > "$OUT/sysfont1"
echo "fixture: $OUT/sysfont1, $OUT/sysfont1.rsrc"
