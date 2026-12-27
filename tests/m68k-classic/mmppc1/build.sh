#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the 68k-to-PowerPC Mixed Mode fixture: a classic 68k application (CODE resources, 68k assembly of our own) whose data fork holds, after
# DATA_OFFSET bytes of text, a PowerPC PEF container that gen_pef.py assembles by hand. Writes OUTDIR/mmppc1 (the data fork) and OUTDIR/mmppc1.rsrc
# (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR] [24|ppcfile]   with ppcfile the SIZE resource does not say is32BitCompatible, but the application's data fork carries the
#                                    PowerPC container, so it runs with 32-bit addressing (GUESS A2); with 24 the SIZE resource does not say it
#                                    either and the container is another file, OUTDIR/mmppc1.lib: 24-bit addressing, and the load is refused
#   environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/mmppc1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
DEFS=()
[[ ${2:-} == 24 ]] && DEFS=(--defsym OTHER_FILE=1)
for n in 0 1; do
	"$TC/m68k-elf-as" -m68000 --register-prefix-optional "${DEFS[@]}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
FLAGS=0080
[[ ${2:-} == 24 || ${2:-} == ppcfile ]] && FLAGS=0000
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/mmppc1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:${FLAGS}0008000000060000"
rm -f "$OUT/mmppc1.lib"
if [[ ${2:-} == 24 ]]; then
	python3 -B -I "$HERE/gen_pef.py" "$OUT/mmppc1" --lead-only
	python3 -B -I "$HERE/gen_pef.py" "$OUT/mmppc1.lib" --bare
else
	python3 -B -I "$HERE/gen_pef.py" "$OUT/mmppc1"
fi
echo "fixture: $OUT/mmppc1, $OUT/mmppc1.rsrc"
