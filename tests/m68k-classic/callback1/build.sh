#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the callback fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, with a dialog ('DLOG' 128
# and 'DITL' 128: two buttons and a static text), an alert ('ALRT' 129 with the same items) and a control ('CNTL' 128, a check box).
# Writes OUTDIR/callback1 (the empty data fork) and OUTDIR/callback1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/callback1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# The dialog, alert and control resources as Inside Macintosh: Macintosh Toolbox Essentials ("Dialog Manager", "Control Manager") lays them out
mapfile -t RES < <(python3 -B -I - <<'PY'
import struct
def p(s): return bytes([len(s)]) + s.encode("mac_roman")
def item(rect, kind, text):
    data = text.encode("mac_roman")
    if len(data) % 2: data += b"\0"
    return struct.pack(">I4hBB", 0, *rect, kind, len(data)) + data
ditl = struct.pack(">h", 2) + item((140, 20, 160, 90), 4, "OK") + item((140, 110, 160, 180), 4, "Cancel") + item((20, 20, 60, 260), 8, "Hello")
dlog = struct.pack(">4hhBBBBih", 60, 60, 260, 360, 1, 1, 0, 0, 0, 0, 128) + p("")
alrt = struct.pack(">4hhH", 50, 50, 210, 350, 128, 0x4444)
cntl = struct.pack(">4hhBBhhhi", 80, 20, 100, 120, 0, 1, 0, 10, 0, 1, 0) + p("Go")
for spec, d in (("DITL:128", ditl), ("DLOG:128", dlog), ("ALRT:129", alrt), ("CNTL:128", cntl)):
    print("%s=hex:%s" % (spec, d.hex()))
PY
)
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/callback1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00800008000000060000" "${RES[@]}"
: > "$OUT/callback1"
echo "fixture: $OUT/callback1, $OUT/callback1.rsrc"
