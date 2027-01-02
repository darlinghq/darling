#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the MeasureText fixture meastext1: usage check_result.py RESULT. Prints PASS or FAIL lines."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    locs = struct.unpack(">5h", data[6:16])
    guard = struct.unpack(">H", data[16:18])[0]
    widths = struct.unpack(">4h", data[18:26])
    if magic != b"MTX1" or stage != 3:
        bad.append("the application stopped at stage %d of 3" % stage)
    if not 0 < widths[0] < widths[1] < widths[2] < widths[3]:
        bad.append("TextWidth gives %s for the prefixes, not growing widths" % (widths,))
    if locs != (0,) + widths:
        bad.append("charLocs is %s, not 0 and the widths %s" % (locs, widths))
    if guard != 0x55AA:
        bad.append("the word behind charLocs changed to 0x%04x" % guard)
if bad:
    print("FAIL: meastext1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: meastext1")
