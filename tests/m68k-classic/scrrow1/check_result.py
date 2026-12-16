#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the screen row fixture scrrow1: usage check_result.py RESULT.
The low-memory globals ScrnBase (the base address of the main screen's memory) and ScreenRow (its row size in bytes) describe the main screen
(Inside Macintosh: Imaging With QuickDraw, "Graphics Devices"), so after SetDepth they are the base address and the row size of the main device's pixel
map at the new depth.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 40:
    bad.append("the result record is %d bytes, not 40 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"SCR1":
        bad.append("bad magic %r" % magic)
    if stage != 3:
        bad.append("the application stopped at step %d of 3" % stage)
    rows = []
    for name, off in (("4 bits", 8), ("8 bits", 24)):
        err, row, base, pmrow, pmbase = struct.unpack(">hhIhI", data[off:off + 14])
        rows.append(pmrow)
        if err != 0:
            bad.append("SetDepth to %s gave %d" % (name, err))
        if pmrow == 0 or pmbase == 0:
            bad.append("%s: the main device has no pixel map (row size %d, base %#x)" % (name, pmrow, pmbase))
        if row != pmrow:
            bad.append("%s: ScreenRow is %d, the main device's row size is %d" % (name, row, pmrow))
        if base != pmbase:
            bad.append("%s: ScrnBase is %#x, the main device's base address is %#x" % (name, base, pmbase))
    if len(rows) == 2 and rows[0] == rows[1]:
        bad.append("the row size did not change with the depth (%d)" % rows[0])
if bad:
    print("FAIL: scrrow1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: scrrow1")
