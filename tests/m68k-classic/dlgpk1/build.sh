#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the packed dialog resource fixture: a pure 68k application (CODE resources, no PowerPC code) in 68k assembly of our own, whose file keeps its 'DLOG', 'DITL', 'CNTL', 'PICT' and 'ICON'
# resources of ID 300 packed (every bit flipped) and has the routine in the Resource Manager's check-load vector unpack them.
# Writes OUTDIR/dlgpk1 (the empty data fork) and OUTDIR/dlgpk1.rsrc (the resource fork, the sidecar the launcher opens).
#   build.sh [OUTDIR]       environment: M68K_TC_PREFIX, the m68k-elf binutils (default $HOME/opt/m68k-toolchain); SIZE_FLAGS, the flags word of the SIZE
#                           resource in hex (default 0080: is32BitCompatible; 4000 gives the application 24-bit addressing)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:-${M68K_BUILD_DIR:-$HOME/.cache/m68k-build}/dlgpk1}
TC=${M68K_TC_PREFIX:-$HOME/opt/m68k-toolchain}/bin
for t in as ld objcopy; do [[ -x $TC/m68k-elf-$t ]] || { echo "build.sh: $TC/m68k-elf-$t not found" >&2; exit 1; }; done
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
# the dialog resources (Inside Macintosh volume I, The Dialog Manager; Macintosh Toolbox Essentials: 'DLOG', 'DITL', 'CNTL'), each stored with every bit flipped.
# The item list has the numbering of the Standard File dialog of CustomGetFile (1 Open, 2 Cancel, 5 Eject, 6 Desktop, 7 file list, 8 folder popup) and, after
# them, a picture item (9), an icon item (10) and a resource control item that reads the 'CNTL' resource (11, ctrlItem + resCtrl): the dialog has 11 items, the built-in one 8.
python3 -B -I - "$OUT" <<'PY'
import struct
import sys

out = sys.argv[1]


def item(rect, kind, data=b""):
    body = struct.pack(">I4hBB", 0, *rect, kind, len(data)) + data
    return body + b"\0" * (len(body) & 1)


items = [
    item((120, 250, 140, 330), 4, b"Open"), item((145, 250, 165, 330), 4, b"Cancel"), item((5, 5, 25, 245), 8, b"A dialog"),
    item((5, 250, 20, 330), 8, b"x"), item((50, 250, 70, 330), 4, b"Eject"), item((75, 250, 95, 330), 4, b"Desktop"),
    item((30, 5, 160, 240), 0), item((5, 5, 25, 245), 0),
    item((170, 5, 186, 21), 64, struct.pack(">H", 300)), item((170, 30, 202, 62), 32, struct.pack(">H", 300)),
    item((170, 70, 190, 150), 7, struct.pack(">H", 300)),
]
ditl = struct.pack(">H", len(items) - 1) + b"".join(items)
dlog = struct.pack(">4hHBBBBIH", 40, 40, 220, 380, 1, 0, 0, 0, 0, 0, 300) + b"\0" + b"\0" + struct.pack(">H", 0)
cntl = struct.pack(">4hhBBhhhIB", 0, 0, 20, 80, 0, 1, 0, 1, 0, 0, 0, 0)
pict = struct.pack(">H4h", 30, 0, 0, 16, 16) + struct.pack(">HH", 0x0011, 0x02FF) + struct.pack(">H", 0x00FF)
icon = bytes(range(128))
flip = lambda b: bytes(x ^ 255 for x in b)
for name, data in (("dlog", dlog), ("ditl", ditl), ("cntl", cntl), ("pict", pict), ("icon", icon)):
    open("%s/%s.packed" % (out, name), "wb").write(flip(data))
PY
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/dlgpk1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" DLOG:300="$OUT/dlog.packed" \
	DITL:300="$OUT/ditl.packed" CNTL:300="$OUT/cntl.packed" PICT:300="$OUT/pict.packed" ICON:300="$OUT/icon.packed" \
	"SIZE:-1=hex:${SIZE_FLAGS:-0080}00080000""00060000"
: > "$OUT/dlgpk1"
echo "fixture: $OUT/dlgpk1, $OUT/dlgpk1.rsrc"
