#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the fcbsc1 fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own that asks the File Manager about its own resource
# file. Its resource fork is an AppleDouble file, OUTDIR/fcbsc1.rsrc, which the launcher unpacks into a temporary file for the Resource Manager.
# Writes OUTDIR/fcbsc1 (the empty data fork) and OUTDIR/fcbsc1.rsrc.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/fcbsc1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/fcbsc1.fork" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" "SIZE:-1=hex:008000080000""00060000"
# an AppleDouble file (RFC 1740): the header, two entries (the Finder info, then the resource fork)
python3 -B -I - "$OUT/fcbsc1.fork" "$OUT/fcbsc1.rsrc" <<'PY'
import struct
import sys
fork = open(sys.argv[1], "rb").read()
head = struct.pack(">II", 0x00051607, 0x00020000) + b"\0" * 16 + struct.pack(">H", 2)
finfo_at = 26 + 24
head += struct.pack(">III", 9, finfo_at, 32) + struct.pack(">III", 2, finfo_at + 32, len(fork))
open(sys.argv[2], "wb").write(head + b"\0" * 32 + fork)
PY
: > "$OUT/fcbsc1"
echo "fixture: $OUT/fcbsc1, $OUT/fcbsc1.rsrc"
