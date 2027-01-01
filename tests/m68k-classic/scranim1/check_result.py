#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the palette animation fixture scranim1: usage check_result.py RESULT.
The main device has 8 bits; Palette2CTab resizes the color table to the palette's 256 entries (Inside Macintosh: Advanced Color Imaging Reference,
"Palette2CTab": "If the structures are not the same size, then Palette2CTab resizes the color-table structure to match the number of entries in
the palette structure"), whether the handle was large enough already (ctSize 0) or 8 bytes; after each AnimatePalette the main device's table
has the animated color at the entry (red, then green). Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, stage, depth, ctsize, small_size, small_ct = struct.unpack(">4sHHHIH", data[:16])
    e1 = struct.unpack(">3H", data[16:22])
    e2 = struct.unpack(">3H", data[22:28])
    if magic != b"SAN1":
        bad.append("bad magic %r" % magic)
    if stage != 8:
        bad.append("the application stopped at stage %d of 8" % stage)
    if depth != 8:
        bad.append("the main device has %d bits, not 8" % depth)
    if ctsize != 255:
        bad.append("Palette2CTab left ctSize %d in the table of 256 entries' size (want 255)" % ctsize)
    if small_size != 8 + 256 * 8 or small_ct != 255:
        bad.append("Palette2CTab made the 8-byte handle %d bytes with ctSize %d (want 2056 and 255)" % (small_size, small_ct))
    if e1 != (0xFFFF, 0, 0):
        bad.append("after the first AnimatePalette the device's entry is %s, not red" % (e1,))
    if e2 != (0, 0xFFFF, 0):
        bad.append("after the second AnimatePalette the device's entry is %s, not green" % (e2,))
if bad:
    print("FAIL: scranim1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: scranim1 (Palette2CTab resizes, AnimatePalette changes the screen's table)")
