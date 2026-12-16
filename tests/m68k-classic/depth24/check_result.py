#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the screen depth fixture depth24: usage check_result.py RESULT WIDTH HEIGHT.
The main device takes the depths 4 and 2 (HasDepth, SetDepth through PaletteDispatch), describes the screen of the size the classic screen
has (ClassicScreenSize) with the standard color table of the depth, and the screen goes back to 8 bits at the end. The standard tables are those of
Inside Macintosh: Imaging With QuickDraw, "Color Tables" (the 16 colors of the 4-bit table; the four of the 2-bit table as Mac OS X 10.14.4 has
them: white, two grays, black). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, width, height = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 96:
    bad.append("the result record is %d bytes, not 96 (the application did not reach its end)" % len(data))
else:
    magic, stage, has4, has2, has5, set4, has4b, d4, rb4 = struct.unpack(">4sHhhhhhHH", data[:20])
    b4 = struct.unpack(">4h", data[20:28])
    gd4 = struct.unpack(">4h", data[28:36])
    ct4, flags4 = struct.unpack(">HH", data[36:40])
    e1_4 = struct.unpack(">3H", data[40:46])
    e15_4 = struct.unpack(">3H", data[46:52])
    ptype, cmp4, set2, d2, rb2 = struct.unpack(">HHhHH", data[52:62])
    b2 = struct.unpack(">4h", data[62:70])
    ct2 = struct.unpack(">H", data[70:72])[0]
    e1_2 = struct.unpack(">3H", data[72:78])
    e2_2 = struct.unpack(">3H", data[78:84])
    err_ent, base4, set8, d8 = struct.unpack(">hIhH", data[84:94])
    want = (0, 0, height, width)
    if magic != b"DEP1":
        bad.append("bad magic %r" % magic)
    if stage != 7:
        bad.append("the application stopped at stage %d of 7" % stage)
    if (has4, has2, has5) != (4, 2, 0):
        bad.append("HasDepth gave %d for 4, %d for 2, %d for 5 (want 4, 2, 0)" % (has4, has2, has5))
    if set4 != 0 or has4b != 4:
        bad.append("SetDepth(4, 1, 1) gave %d, and HasDepth(4) afterwards %d" % (set4, has4b))
    if d4 != 4:
        bad.append("the main device's pixel map is %d bits deep after SetDepth(4)" % d4)
    if rb4 != width // 2:
        bad.append("the 4-bit pixel map's rowBytes is %d, not %d" % (rb4, width // 2))
    if b4 != want or gd4 != want:
        bad.append("4 bits: the pixel map's bounds %s and gdRect %s are not the screen's %s" % (b4, gd4, want))
    if base4 == 0:
        bad.append("the 4-bit pixel map has no baseAddr")
    if (ptype, cmp4) != (0, 4):
        bad.append("the 4-bit pixel map has pixelType %d and cmpSize %d (want 0 and 4: indexed)" % (ptype, cmp4))
    if ct4 != 15 or flags4 != 0x8000:
        bad.append("the 4-bit color table has ctSize %d and ctFlags 0x%04x (want 15, 0x8000)" % (ct4, flags4))
    if e1_4 != (0xFC00, 0xF37D, 0x052F) or e15_4 != (0, 0, 0):
        bad.append("the 4-bit color table's entries 1 and 15 are %s and %s, not the standard yellow and black" % (e1_4, e15_4))
    if err_ent != 0:
        bad.append("cscSetEntries on the 4-bit screen gave %d" % err_ent)
    if set2 != 0 or d2 != 2:
        bad.append("SetDepth(2) gave %d and the pixel map is %d bits deep" % (set2, d2))
    if rb2 != width // 4:
        bad.append("the 2-bit pixel map's rowBytes is %d, not %d" % (rb2, width // 4))
    if b2 != want:
        bad.append("2 bits: the pixel map's bounds are %s, not the screen's %s" % (b2, want))
    if ct2 != 3 or e1_2 != (0xACAC,) * 3 or e2_2 != (0x5555,) * 3:
        bad.append("the 2-bit color table has ctSize %d, entries 1 and 2 %s and %s (want 3, 0xACAC and 0x5555 grays)" % (ct2, e1_2, e2_2))
    if set8 != 0 or d8 != 8:
        bad.append("SetDepth(8) afterwards gave %d and the pixel map is %d bits deep" % (set8, d8))
if bad:
    print("FAIL: depth24")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: depth24 (HasDepth, SetDepth, device pixel map and color table at 4 and 2 bits)")
