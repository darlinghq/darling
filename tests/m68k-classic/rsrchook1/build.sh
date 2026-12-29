#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the rsrchook1 fixture: a pure 68k application (CODE resources) in 68k assembly of our own, with four 'TEST' resources, a CODE segment and
# the resources of mktool.py whose bytes have every bit flipped. Writes OUTDIR/rsrchook1 (the empty data fork) and OUTDIR/rsrchook1.rsrc (the resource fork, the sidecar the
# launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); SIZE_FLAGS, the flags word of the
#                           SIZE resource in hex (default 0080: is32BitCompatible; 4000 gives the application 24-bit addressing)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/rsrchook1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
FLAGS=${SIZE_FLAGS:-0080}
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
asm code2.s code2
python3 -B -I -c 'import sys; d = open(sys.argv[1], "rb").read(); open(sys.argv[2], "wb").write(bytes(b ^ 0xFF for b in d))' \
	"$OUT/code2.bin" "$OUT/code2.packed"
python3 -B -I "$HERE/mktool.py" "$OUT"
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/rsrchook1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" CODE:2:0x20="$OUT/code2.packed" \
	"SIZE:-1=hex:${FLAGS}00080000""00060000" "PICT:202:0x20=$OUT/tool-PICT.packed" "PICT:205:0x20=$OUT/tool-PICT.packed" "PICT:206:0x20=$OUT/tool-PICT.packed" "ICON:201:0x20=$OUT/tool-ICON.packed" "cicn:203:0x20=$OUT/tool-cicn.packed" \
	"MENU:201:0x20=$OUT/tool-MENU.packed" "DLOG:204:0x20=$OUT/tool-DLOG.packed" "DITL:204:0x20=$OUT/tool-DITL.packed" \
	"TEST:128=hex:41424344" "TEST:129:0x20=hex:10203040" "TEST:130=hex:43434343" "TEST:131:0x20=hex:44444444"
: > "$OUT/rsrchook1"
echo "fixture: $OUT/rsrchook1, $OUT/rsrchook1.rsrc"
