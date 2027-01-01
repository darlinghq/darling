#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Builds the cursor fixture: a pure 68k application that paints a window, black on the left and white on the right, sets a
# cursor and waits. For looking at the cursor over both halves; the images are checked by tests/src/qd_cursor_image.c.
#   build.sh OUTDIR [KIND]    KIND: 0 SetCursor from memory, 1 the 'CURS' resource (GetCursor), 2 the 'crsr' resource
#                             (GetCCursor, SetCCursor); environment: M68K_TC_PREFIX (default /usr)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
OUT=${1:?usage: build.sh OUTDIR [KIND]}
TC=${M68K_TC_PREFIX:-/usr}/bin
mkdir -p "$OUT"
for n in 0 1; do
	"$TC/m68k-elf-as" -m68030 --register-prefix-optional --defsym KIND="${2:-0}" -I "$HERE" -o "$OUT/code$n.o" "$HERE/code$n.s"
	"$TC/m68k-elf-ld" -Ttext=0 --entry=0 -o "$OUT/code$n.elf" "$OUT/code$n.o"
	"$TC/m68k-elf-objcopy" -O binary -j .text "$OUT/code$n.elf" "$OUT/code$n.bin"
done
python3 -B -I - "$OUT" <<'PY'
import struct, sys
out = sys.argv[1]
# a black square with a white ring, and a row of data bits without mask at the top
data = [0xFFFF] + [0] * 4 + [0x07E0] * 6 + [0] * 5
mask = [0] * 2 + [0x3FFC] * 12 + [0] * 2
words = struct.pack(">32H", *data, *mask)
open(out + "/curs", "wb").write(words + struct.pack(">hh", 8, 8))
# the same shape in color: red in the white ring
pixmap_at, table_at = 96, 96 + 50
pixels_at = table_at + 8 + 2 * 8
crsr = struct.pack(">HIIIHI", 0x8001, pixmap_at, pixels_at, 0, 0, 0) + words + struct.pack(">hhII", 8, 8, 0, 0)
pixmap = struct.pack(">IHhhhhHHIIIHHHHIII", 0, 0x8000 | 2, 0, 0, 16, 16, 0, 0, 0, 0x480000, 0x480000, 0, 1, 1, 1, 0, table_at, 0)
table = struct.pack(">IHH", 0, 0, 1) + struct.pack(">4H", 0, 0xFFFF, 0, 0) + struct.pack(">4H", 1, 0xFFFF, 0xFFFF, 0xFFFF)
# index 1 (white) where there is no data bit, index 0 (red) where there is one
pixels = b"".join(struct.pack(">H", ~row & 0xFFFF) for row in data)
open(out + "/crsr", "wb").write(crsr + pixmap + table + pixels)
PY
python3 -B -I "$HERE/../common/mkrsrc.py" "$OUT/cursor1.rsrc" CODE:0="$OUT/code0.bin" CODE:1:0x20="$OUT/code1.bin" \
	"SIZE:-1=hex:00800008000000060000" "CURS:128=$OUT/curs" "crsr:128=$OUT/crsr"
: > "$OUT/cursor1"
echo "fixture: $OUT/cursor1, $OUT/cursor1.rsrc"
