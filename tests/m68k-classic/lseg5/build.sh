#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the fixture lseg5: a pure 68k application (CODE resources 0 to 2, 24-bit addressing) and a second resource file holding CODE 3, in
# 68k assembly of our own. Writes OUTDIR/lseg5 and OUTDIR/lseg5more (empty data forks), the application's resource fork in the .rsrc sidecar
# the launcher opens and that of the second file in its AppleDouble sidecar ._lseg5more.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/lseg5}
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
asm segment.s code2 --defsym SEG=2
asm segment.s code3 --defsym SEG=3
# SIZE -1: acceptSuspendResumeEvents (so the application is in a window of its own, not on the classic screen), not 32-bit compatible
# (24-bit addressing: the application's records are in the zone below 16 MiB), a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/lseg5.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" CODE:2:0x20="$OUT/code2.bin" \
	"SIZE:-1=hex:40000008000000060000"
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/lseg5more.rsrc" CODE:3="$OUT/code3.bin"
# the resource fork of the second file as its AppleDouble sidecar (RFC 1740: magic, version 2, one entry, ID 2 the resource fork)
python3 -B -I -c 'import struct, sys
fork = open(sys.argv[1], "rb").read()
open(sys.argv[2], "wb").write(struct.pack(">LL16xHLLL", 0x00051607, 0x00020000, 1, 2, 38, len(fork)) + fork)' "$OUT/lseg5more.rsrc" "$OUT/._lseg5more"
rm "$OUT/lseg5more.rsrc"
: > "$OUT/lseg5"
: > "$OUT/lseg5more"
echo "fixture: $OUT/lseg5, $OUT/lseg5.rsrc"
