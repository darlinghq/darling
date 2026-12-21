#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the copybits1 fixture: usage check_result.py RESULT EXIT_STATUS [USE_PICT]. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
use_pict = int(sys.argv[3]) if len(sys.argv) > 3 else 0
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 288:
    bad.append("the result record is %d bytes, not 288 (the application did not reach its end)" % len(data))
else:
    if data[:4] != b"CPB1":
        bad.append("bad magic %r" % data[:4])
    if use_pict and data[286] != 1:
        bad.append("DrawPicture did not position its LongText, DHText, DVText and DHDVText glyphs at their recorded text locations")
    expect = [("the red square", (0xFFFF, 0, 0)), ("the blue square", (0, 0, 0xFFFF)), ("the white of the world", (0xFFFF, 0xFFFF, 0xFFFF))]
    for i, depth in enumerate((8, 16, 32)):
        for j, (what, rgb) in enumerate(expect[:2]):
            got = struct.unpack(">HHH", data[220 + 12 * i + 6 * j:226 + 12 * i + 6 * j])
            if got != rgb:
                bad.append("a world of %d bits: %s of the world itself reads %04x %04x %04x, not %04x %04x %04x" % ((depth, what) + got + rgb))
    # qd.screenBits after SetDepth describes the main screen as the main device's pixel map does (Imaging With QuickDraw, "BitMap": the
    # entire main screen): its base address, its row size and its bounds
    sb = struct.unpack(">IH4h", data[256:270])
    md = struct.unpack(">IH4h", data[272:286])
    if sb[0] != md[0] or sb[1] & 0x3FFF != md[1] & 0x3FFF or sb[2:] != md[2:]:
        bad.append("qd.screenBits after SetDepth is base 0x%08x rowBytes 0x%04x bounds %s, the main device's pixel map is base 0x%08x rowBytes 0x%04x bounds %s" % (sb[:2] + (sb[2:],) + md[:2] + (md[2:],)))
    names = ("the BitMap at offset 2 of each port", "the world's PixMap and the BitMap at offset 2 of the window", "the BitMap at offset 2 of the world and the window's PixMap", "the BitMap at offset 2 of the world and qd.screenBits")
    for v in range(struct.unpack(">H", data[270:272])[0]):
        for i, depth in enumerate((8, 16, 32)):
            for j, (what, rgb) in enumerate(expect):
                at = 4 + 18 * (3 * v + i) + 6 * j
                got = struct.unpack(">HHH", data[at:at + 6])
                if got != rgb:
                    bad.append("CopyBits with %s, a world of %d bits: %s reads %04x %04x %04x in the window, not %04x %04x %04x" % ((names[v], depth, what) + got + rgb))
if bad:
    print("FAIL: copybits1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: copybits1")
