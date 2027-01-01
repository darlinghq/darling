#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the unload-from-inside fixture: a pure 68k application (CODE resources, 24-bit addressing, a 512 KB partition) in 68k assembly of
# our own. Writes OUTDIR/lseg4 (the empty data fork) and OUTDIR/lseg4.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/lseg4}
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
asm code1.s code1
res=()
for n in 2 3 4 5 6 7; do
	asm segment.s code$n --defsym SEG=$n
	res+=("CODE:$n:0x20=$OUT/code$n.bin")
done
# SIZE -1: acceptSuspendResumeEvents (so the application is in a window of its own, not on the classic screen), not 32-bit compatible
# (24-bit addressing: the application's records are in the zone below 16 MiB), a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/lseg4.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" "${res[@]}" \
	"SIZE:-1=hex:40000008000000060000"
: > "$OUT/lseg4"
echo "fixture: $OUT/lseg4, $OUT/lseg4.rsrc"
