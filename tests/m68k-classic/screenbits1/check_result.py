#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the screen memory fixture screenbits1: usage check_result.py RESULT EXIT_STATUS ADDRESSING.
A pixel that a program writes into the screen's memory (qd.screenBits), or draws there through a port on the screen, is taken by the window that shows it, and is not lost when the Window Manager paints
the window or the desk.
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
    top, left, bottom, right, winbefore, blockafter, deskafter, winafter, winagain = struct.unpack(">9H", data[14:32])
    drawnbefore, drawnblock, drawnafter = struct.unpack(">3H", data[32:38])
    if magic != b"SBT1":
        bad.append("bad magic %r" % magic)
    if stage != 6:
        bad.append("the application stopped at stage %d of 6" % stage)
    if base == 0 or rowbytes == 0:
        bad.append("qd.screenBits is empty (baseAddr 0x%08x, rowBytes %d)" % (base, rowbytes))
    elif addressing == 24 and base >= 1 << 24:
        bad.append("qd.screenBits.baseAddr 0x%08x is not 24-bit memory" % base)
    if winbefore != 0x0100:
        bad.append("the window that shows the pixel the program wrote into the screen's memory reads 0x%04x for GetPixel, not 0x0100 (the Window Manager did not take it)" % winbefore)
    if blockafter != 0x0100:
        bad.append("the pixel in the window's place in the screen's memory is 0x%04x after the window was hidden and shown, not 0x0100 (it was painted over)" % blockafter)
    if deskafter != 0x0100:
        bad.append("the pixel on the desk is 0x%04x after the window was hidden and shown, not 0x0100 (it was lost)" % deskafter)
    if winafter != 0x0100:
        bad.append("the window reads 0x%04x for GetPixel after it was hidden and shown, not 0x0100" % winafter)
    if winagain != 0x0100:
        bad.append("the window reads 0x%04x for GetPixel at a pixel the program wrote later, not 0x0100 (the write was not found)" % winagain)
    if drawnbefore != 0x0100:
        bad.append("GetPixel where the program painted over the window through the Window Manager's port is 0x%04x, not 0x0100 (the window did not take it)" % drawnbefore)
    if drawnblock != 0x0100 or drawnafter != 0x0100:
        bad.append("after the window was hidden and shown the painted pixel is 0x%04x in the screen's memory and 0x%04x in the window, not 0x0100 (it was lost)" % (drawnblock, drawnafter))
if bad:
    print("FAIL: screenbits1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: screenbits1")
