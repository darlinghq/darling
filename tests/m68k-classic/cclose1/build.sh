#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the classic screen close fixture cclose1: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with the
# bundle signature CCL1 (a BNDL resource) and the SIZE resource that SIZE_FLAGS gives. Writes OUTDIR/cclose1 (the empty data fork) and
# OUTDIR/cclose1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: SIZE_FLAGS (four hex digits, the SIZE resource's flags word, default 0040: isHighLevelEventAware, no
#                           acceptSuspendResumeEvents, so the program gets the classic screen; "none" for no SIZE resource), HANDLE (1: the program
#                           quits on the quit Apple event, default; 0: it ignores it), M68K_TC_PREFIX
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/cclose1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
FLAGS=${SIZE_FLAGS:-0040}
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym HANDLE="${HANDLE:-1}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# BNDL: the owner CCL1, ID 0, no types (Inside Macintosh volume III, Finder Interface)
RES=(CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" "BNDL:128=hex:43434C31 0000 FFFF")
# SIZE: the flags (without the 32-bit-compatible flag: a 24-bit application), a 512 KB preferred and a 384 KB minimum partition
[[ $FLAGS == none ]] || RES+=("SIZE:-1=hex:${FLAGS}0008000000060000")
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/cclose1.rsrc" "${RES[@]}"
: > "$OUT/cclose1"
echo "fixture: $OUT/cclose1, $OUT/cclose1.rsrc"
