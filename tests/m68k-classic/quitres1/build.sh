#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the quitres1 fixtures: pure 68k applications (CODE resources) in our own assembly, one for each way of ending.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/quitres1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
asm() { # asm SOURCE NAME [as options]
	local src=$1 name=$2; shift 2
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" "$@" -o "$OUT/$name.o" "$HERE/$src"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$name.elf" "$OUT/$name.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$name.elf" "$OUT/$name.bin"
}
asm code0.s code0
ending=0
for name in exit return crash; do
	asm code1.s "code1-$name" --defsym ENDING=$ending
	# SIZE -1: acceptSuspendResumeEvents (no display is needed), a 512 KB preferred and a 384 KB minimum partition, 24-bit addressing
	python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/quitres-$name.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1-$name.bin" \
		"SIZE:-1=hex:400000080000""00060000"
	: > "$OUT/quitres-$name"
	ending=$((ending + 1))
done
echo "fixtures: $OUT/quitres-{exit,return,crash}"
