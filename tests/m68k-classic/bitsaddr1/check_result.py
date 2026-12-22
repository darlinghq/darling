#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the port BitMap fixture bitsaddr1: usage check_result.py RESULT.
SetPortBits stores the BitMap in the port's portBits, also without a base address; a base address the program stores there afterwards is where the
port draws; qd.screenBits gives the port the screen again (Inside Macintosh: Imaging With QuickDraw, "SetPortBits"). Prints PASS or FAIL lines."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 24:
    bad.append("the result record is %d bytes, not 24 (the application did not reach its end)" % len(data))
else:
    magic, stage, row_bytes, top, left, bottom, right, inside, outside, before, after, screen_rb, back_rb = struct.unpack(">4sHH4h4BHH", data)
    if magic != b"PBT1":
        bad.append("bad magic %r" % magic)
    if stage != 3:
        bad.append("the application stopped at stage %d of 3" % stage)
    if row_bytes != 62 or (top, left, bottom, right) != (0, 0, 100, 480):
        bad.append("portBits after SetPortBits has rowBytes %d and bounds %s, not 62 and (0, 0, 100, 480)" % (row_bytes, (top, left, bottom, right)))
    if inside != 0xFF:
        bad.append("the image has 0x%02x inside the rectangle, not 0xFF" % inside)
    if outside != 0:
        bad.append("the image has 0x%02x outside the rectangle, not 0" % outside)
    if before != 42 or after != before:
        bad.append("the screen byte went from %d to %d, not staying 42" % (before, after))
    if back_rb != screen_rb:
        bad.append("portBits.rowBytes after SetPortBits(qd.screenBits) is %d, not %d" % (back_rb, screen_rb))
if bad:
    print("FAIL: bitsaddr1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: bitsaddr1")
