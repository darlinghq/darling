#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the stored window definition fixture wdefstore1: a pure 68k application (CODE resources and a WDEF, no PowerPC code) in 68k assembly of our own.
# Writes OUTDIR/wdefstore1 (the empty data fork) and OUTDIR/wdefstore1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS, the SIZE flags word as 4 hex digits (default 4000: acceptSuspendResumeEvents, so each
#                           window is a window of the window system, and a 24-bit application); M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/wdefstore1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in code0 code1 wdef; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/$n.o" "$HERE/$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$n.elf" "$OUT/$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$n.elf" "$OUT/$n.bin"
done
# a 512 KB preferred and a 384 KB minimum partition
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/wdefstore1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	WDEF:128:0x20="$OUT/wdef.bin" "SIZE:-1=hex:${SIZE_FLAGS:-4000}0008000000060000"
: > "$OUT/wdefstore1"
echo "fixture: $OUT/wdefstore1, $OUT/wdefstore1.rsrc"
