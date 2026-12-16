#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the classic screen's own-desk fixture (cscreen5): usage check_result.py WORK [case].
WORK has CSCR5.m1 (see code1.s): the record and the screen's pixels after the program painted, in the port of a screen-sized window
behind its document window, a desk of black and white rows and a black palette (40, 10, 250, 60) with a white hole (50, 20, 100, 50).
The window was made visible by NewWindow, so its visRgn is not empty and its drawing is on the screen where no window covers it.
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
case = sys.argv[2] if len(sys.argv) > 2 else "screen24"
RECORD = 28
bad = []
try:
    data = open(os.path.join(work, "CSCR5.m1"), "rb").read()
except OSError:
    data = b""
if len(data) < RECORD:
    print("FAIL: cscreen5\n  CSCR5.m1 is %d bytes (the application did not get that far)" % len(data))
    sys.exit(1)
magic, stage = struct.unpack(">4sH", data[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", data[6:20])
vis_new, vis_end, updates = struct.unpack(">3H", data[20:26])
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
if magic != b"CSC5" or stage != 4:
    bad.append("bad magic %r or stage %d (1, 2: NewWindow failed)" % (magic, stage))
if vis_new:
    bad.append("the visRgn of the screen-sized window is empty right after NewWindow")
if vis_end:
    bad.append("the visRgn of the screen-sized window is empty after the event loop")
pixels = data[RECORD:]
if (width, height) != (512, 342) or row_bytes == 0 or len(pixels) < row_bytes * height:
    bad.append("the screen is %dx%d with %d bytes of pixels" % (width, height, len(pixels)))
else:
    depth = row_bytes * 8 // width

    def pixel(y, x):
        if depth == 1:
            return "black" if pixels[y * row_bytes + x // 8] & (0x80 >> (x % 8)) else "white"
        if depth == 8:
            return {0: "white", 255: "black"}.get(pixels[y * row_bytes + x], "index %d" % pixels[y * row_bytes + x])
        if depth == 32:
            v = pixels[y * row_bytes + 4 * x + 1:y * row_bytes + 4 * x + 4]
            return {b"\0\0\0": "black", b"\xff\xff\xff": "white"}.get(bytes(v), v.hex())
        return "depth %d" % depth

    def expect(y, x, colour, what):
        got = pixel(y, x)
        if got != colour:
            bad.append("the screen at (%d, %d), %s, is %s, not %s" % (y, x, what, got, colour))

    for y, x in ((45, 15), (120, 30), (200, 55), (245, 12)):
        expect(y, x, "black", "the palette")
    for y, x in ((55, 25), (75, 35), (95, 45)):
        expect(y, x, "white", "the palette's hole")

    def check_lines(rows, columns, what):
        """each row of the area is one colour, and the rows alternate black and white: the program's desk, not the Window Manager's
        gray of alternating pixels"""
        previous = None
        for y in rows:
            colours = {pixel(y, x) for x in columns}
            if len(colours) != 1:
                bad.append("%s: row %d is %s, not one colour (the program's desk is not there)" % (what, y, "/".join(sorted(colours))))
                return
            colour = colours.pop()
            if colour == previous:
                bad.append("%s: rows %d and %d are both %s (the rows do not alternate)" % (what, y - 1, y, colour))
                return
            previous = colour

    check_lines(range(100, 330), range(70, 150), "left of the document window")
    check_lines(range(262, 336), range(200, 500), "below the document window")
if bad:
    print("FAIL: cscreen5 (%s)" % case)
    for line in bad[:30]:
        print("  " + line)
    sys.exit(1)
print("PASS: cscreen5 (%s, %d update events of the screen-sized window)" % (case, updates))
