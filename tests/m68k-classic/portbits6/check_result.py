#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window port fixture (portbits6): usage check_result.py RESULT EXIT_STATUS ADDRESSING [MODE].
On the classic screen (MODE screen, the default) the memory that portBits names is the memory of qd.screenBits (Inside Macintosh: Imaging With QuickDraw, "GrafPort"), so what the program writes through one it reads through the other and QuickDraw draws into both.
A window that NewWindow made has a GrafPort: its portBits is a BitMap whose rowBytes has the two high bits clear and whose baseAddr is memory
that the program can write (below 16 MiB for a 24-bit program), and a pixel set in that memory is the one QuickDraw reads and the one it paints.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, addressing = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
mode = sys.argv[4] if len(sys.argv) > 4 else "screen"
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 44:
    bad.append("the result record is %d bytes, not 44 (the application did not reach its end; exit status %d)" % (len(data), rc))
else:
    magic, stage, _pad, base, rowbytes = struct.unpack(">4sHHIH", data[:14])
    top, left, bottom, right, before, written, painted, last = struct.unpack(">8H", data[14:30])
    scrbase, via_port, via_scr, paint_scr = struct.unpack(">IHHH", data[32:42])
    if magic != b"PBT6":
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
    if not (top <= 30 < bottom and left <= 20 < right):
        bad.append("portBits.bounds (%d, %d, %d, %d) do not hold the local point (20, 30)" % (top, left, bottom, right))
    if before != 0:
        bad.append("GetPixel(20, 30) on the cleared window is 0x%04x, not 0" % before)
    if written != 0x0100:
        bad.append("the pixel the program set in the memory of portBits is 0x%04x for GetPixel, not 0x0100" % written)
    if painted != 0x0100:
        bad.append("the pixel PaintRect painted reads 0x%04x in the memory of portBits, not 0x0100" % painted)
    if mode == "screen":
        if scrbase != base:
            bad.append("portBits.baseAddr 0x%08x is not the memory of qd.screenBits, 0x%08x" % (base, scrbase))
        if via_port != 0x0100:
            bad.append("the pixel the program set through portBits reads 0x%04x through qd.screenBits, not 0x0100" % via_port)
        if via_scr != 0x0100:
            bad.append("GetPixel reads 0x%04x for the pixel the program set through qd.screenBits, not 0x0100" % via_scr)
        if paint_scr != 0x0100:
            bad.append("the pixel PaintRect painted reads 0x%04x through qd.screenBits, not 0x0100" % paint_scr)
    if last != 0:
        bad.append("a pixel outside the painted rectangle reads 0x%04x in the memory of portBits, not 0" % last)
if bad:
    print("FAIL: portbits6")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: portbits6")
