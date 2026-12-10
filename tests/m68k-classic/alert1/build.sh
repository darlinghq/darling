#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the alert fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own that shows StopAlert(128) from
# ALRT 128 and DITL 128 (alert1.r, compiled with src/frameworks/Carbon/Classic/resources/rsrc_compile.py). Writes OUTDIR/alert1 (the empty data
# fork) and OUTDIR/alert1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/alert1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# the application's resources: the code as 'data' statements (rsrc_compile.py, the compiler of the System resources, reads the .r files)
python3 -B -I - "$OUT" <<'PY'
import sys
out = sys.argv[1]
with open(out + "/code.r", "w") as r:
    for n, attrs in ((0, ""), (1, ", purgeable")):
        b = open("%s/code%d.bin" % (out, n), "rb").read()
        body = "\n".join('    $"%s"' % b[i:i + 16].hex() for i in range(0, len(b), 16))
        r.write("data 'CODE' (%d%s) {\n%s\n};\n" % (n, attrs, body))
    r.write("data 'SIZE' (-1) {\n    $\"00800008000000060000\"\n};\n")
PY
python3 -B -I "$HERE/../../../src/frameworks/Carbon/Classic/resources/rsrc_compile.py" "$OUT/alert1.rsrc" "$OUT/code.r" "$HERE/alert1.r"
: > "$OUT/alert1"
echo "fixture: $OUT/alert1, $OUT/alert1.rsrc"
