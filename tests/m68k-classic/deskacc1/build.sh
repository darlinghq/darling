#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds a stand-alone DRVR resource fixture written in 68K assembly.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/deskacc1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
"$TC/m68k-elf-as" -m68030 --register-prefix-optional -o "$OUT/driver.o" "$HERE/driver.s"
"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/driver.elf" "$OUT/driver.o"
"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/driver.elf" "$OUT/driver.bin"
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/deskacc1.rsrc" DRVR:20:0x04="$OUT/driver.bin"
: > "$OUT/deskacc1"
echo "fixture: $OUT/deskacc1, $OUT/deskacc1.rsrc"
