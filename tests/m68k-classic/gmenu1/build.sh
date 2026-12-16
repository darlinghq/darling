#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the gmenu1 fixture: a pure 68k application (CODE resources) in 68k assembly of our own. Writes OUTDIR/gmenu1 (the empty data fork) and
# OUTDIR/gmenu1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); SIZE_FLAGS, the flags word of the SIZE
#                           resource in hex (default 4000: acceptSuspendResumeEvents: the application is in a window of its own, so no display is needed)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/gmenu1}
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
# SIZE -1: the flags word, a 512 KB preferred and a 384 KB minimum partition; without is32BitCompatible (0x0080) the application has 24-bit addressing
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/gmenu1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${SIZE_FLAGS:-4000}00080000""00060000" \
	"MENU:1000=hex:03e80000000000000000ffffffff01141941626f7574205072696e6365206f66205065727369612e2e2e00000000012d0000000000"
: > "$OUT/gmenu1"
echo "fixture: $OUT/gmenu1, $OUT/gmenu1.rsrc"
 