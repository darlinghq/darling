#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes the resources of the rsrchook1 fixture that the Toolbox loads by itself, each with every bit flipped (the fixture's own
"packed" form), to OUTDIR/tool-TYPE.packed. Layouts: Inside Macintosh volume I (PICT, ICON, MENU, DLOG, DITL) and volume V ('cicn')."""
import struct
import sys

out = sys.argv[1]
rect = lambda t, l, b, r: struct.pack(">4h", t, l, b, r)
# a version 1 picture that draws nothing
pict = rect(3, 4, 35, 36)
pict = struct.pack(">h", 2 + len(pict) + 3) + pict + bytes([0x11, 0x01, 0xFF])
icon = bytes([0x12, 0x34, 0x56, 0x78]) * 32
# an 8 x 8 'cicn' of 1 bit: PixMap, mask BitMap, BitMap, data handle, mask, bitmap, color table, pixels
bounds = rect(0, 0, 8, 8)
pixmap = struct.pack(">LH", 0, 0x8000 | 2) + bounds + struct.pack(">HHLLLHHHHLLL", 0, 0, 0, 0x480000, 0x480000, 0, 1, 1, 1, 0, 0, 0)
bitmap = struct.pack(">LH", 0, 2) + bounds
colors = struct.pack(">LHH", 0, 0, 1) + struct.pack(">4H", 0, 0xFFFF, 0xFFFF, 0xFFFF) + struct.pack(">4H", 1, 0, 0, 0)
cicn = pixmap + bitmap + bitmap + bytes(4) + bytes([0xFF, 0] * 8) + bytes([0xAA, 0] * 8) + colors + bytes([0x55, 0] * 8)
pstr = lambda s: bytes([len(s)]) + s
item = lambda s: pstr(s) + bytes(4)
menu = struct.pack(">hhhhhL", 201, 0, 0, 0, 0, 0xFFFFFFFF) + pstr(b"Tool") + item(b"One") + item(b"Two") + item(b"Three") + b"\0"
dlog = rect(50, 50, 150, 250) + struct.pack(">hBBBBLh", 2, 0, 0, 0, 0, 0, 204) + pstr(b"")
ditl = struct.pack(">h", 0) + bytes(4) + rect(11, 22, 31, 82) + bytes([4, 2]) + b"OK"
for name, data in (("PICT", pict), ("ICON", icon), ("cicn", cicn), ("MENU", menu), ("DLOG", dlog), ("DITL", ditl)):
    with open("%s/tool-%s.packed" % (out, name), "wb") as f:
        f.write(bytes(b ^ 0xFF for b in data))
