#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the aevent1 fixture: a pure 68k application, aware of high-level events, which processes the Apple event of its launch with handlers
# for two of the required events. Writes OUTDIR/aevent1 (the empty data fork) and OUTDIR/aevent1.rsrc.
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); OAPP_HANDLER (1 or 0,
#                           default 1): whether one of the two handlers is for 'oapp'; SIZE_FLAGS (default 00c0)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/aevent1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for name in code0 code1; do
	"$TC/m68k-elf-as" -m68030 --defsym OAPP_HANDLER="${OAPP_HANDLER:-1}" --register-prefix-optional -I "$HERE" -o "$OUT/$name.o" "$HERE/$name.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/$name.elf" "$OUT/$name.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/$name.elf" "$OUT/$name.bin"
done
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/aevent1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${SIZE_FLAGS:-00c0}00080000""00060000"
: > "$OUT/aevent1"
echo "fixture: $OUT/aevent1, $OUT/aevent1.rsrc"
