#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the launch1 fixture: two pure 68k applications (CODE resources) in 68k assembly of our own. Writes OUTDIR/launch1 and OUTDIR/launch1b (the
# empty data forks) and OUTDIR/launch1.rsrc and OUTDIR/launch1b.rsrc (the resource forks, the sidecars the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/launch1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
asm() { # asm SOURCE NAME
	local src=$1 name=$2
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/$name.o" "$HERE/$src"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$name.elf" "$OUT/$name.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$name.elf" "$OUT/$name.bin"
}
asm code0.s code0
asm codea.s codea
asm codeb.s codeb
# SIZE -1: acceptSuspendResumeEvents (the application is in a window of its own, so no display is needed), a 512 KB preferred and a 384 KB minimum partition
for app in launch1:codea launch1b:codeb; do
	python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/${app%%:*}.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/${app##*:}.bin" \
		"SIZE:-1=hex:400000080000""00060000"
	: > "$OUT/${app%%:*}"
done
echo "fixture: $OUT/launch1, $OUT/launch1b"
