#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window port fixture (portbits2): usage check_result.py RESULT EXIT_STATUS ADDRESSING.
A window that NewWindow made has a GrafPort: its portBits is a BitMap whose rowBytes has the two high bits clear and whose baseAddr is memory
that the program can write (below 16 MiB for a 24-bit program), and a pixel set in that memory is the one QuickDraw reads and the one it paints, also after SetOrigin has moved the local coordinates (the bounds move with the port rectangle).
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, addressing = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 40:
    bad.append("the result record is %d bytes, not 40 (the application did not reach its end; exit status %d)" % (len(data), rc))
else:
    magic, stage, _pad, base, rowbytes = struct.unpack(">4sHHIH", data[:14])
    top0, left0, bottom0, right0, before, written, painted, last = struct.unpack(">8H", data[14:30])
    top, left, bottom, right = struct.unpack(">4H", data[30:38])
    if magic != b"PBT2":
        bad.append("bad magic %r" % magic)
    if stage != 5:
        bad.append("the application stopped at stage %d of 5" % stage)
    if rowbytes == 0 or rowbytes & 0xC000:
        bad.append("portBits.rowBytes is 0x%04x: a BitMap has no flag bits (0xC000 is a CGrafPort's portVersion: the program read a color port)" % rowbytes)
    if base == 0:
        bad.append("portBits.baseAddr is NIL")
    elif addressing == 24 and base >= 1 << 24:
        bad.append("portBits.baseAddr 0x%08x is not 24-bit memory" % base)
    # the bounds map local coordinates to the display: (20, 30) is inside them
    s16 = lambda v: v - 65536 if v >= 32768 else v
    top, left, bottom, right = map(s16, (top, left, bottom, right))
    top0, left0, bottom0, right0 = map(s16, (top0, left0, bottom0, right0))
    if (top, left, bottom, right) != (top0 + 50, left0 + 60, bottom0 + 50, right0 + 60):
        bad.append("portBits.bounds after SetOrigin(60, 50) are (%d, %d, %d, %d), not the bounds before, (%d, %d, %d, %d), moved by 50 down and 60 right"
                   % (top, left, bottom, right, top0, left0, bottom0, right0))
    if not (top <= 70 < bottom and left <= 80 < right):
        bad.append("portBits.bounds (%d, %d, %d, %d) do not hold the local point (80, 70)" % (top, left, bottom, right))
    if before != 0:
        bad.append("GetPixel(20, 30) on the cleared window is 0x%04x, not 0" % before)
    if written != 0x0100:
        bad.append("the pixel the program set in the memory of portBits is 0x%04x for GetPixel, not 0x0100" % written)
    if painted != 0x0100:
        bad.append("the pixel PaintRect painted reads 0x%04x in the memory of portBits, not 0x0100" % painted)
    if last != 0:
        bad.append("a pixel outside the painted rectangle reads 0x%04x in the memory of portBits, not 0" % last)
if bad:
    print("FAIL: portbits2")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: portbits2")
