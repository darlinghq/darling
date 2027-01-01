#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the classic screen's desktop fixture (cscreen4): usage check_result.py WORK [screen|menu].
WORK has CSCR4.m1 (see code1.s): the screen after a window as large as the screen was painted black, with a white square at its
bottom left. The menu bar and the screen's rounded corners are not part of the desktop, so they stay. In the case menu WORK also has
CSCR4.m2 (after MenuSelect) and held.ppm, the picture of the screen's window (at scale 2) while the menu File was held down over the
black window: the menu is white with black text. Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
case = sys.argv[2] if len(sys.argv) > 2 else "screen"
RECORD = 28
bad = []
try:
    data = open(os.path.join(work, "CSCR4.m1"), "rb").read()
except OSError:
    data = b""
if len(data) < RECORD:
    print("FAIL: cscreen4\n  CSCR4.m1 is %d bytes (the application did not get that far)" % len(data))
    sys.exit(1)
magic, stage = struct.unpack(">4sH", data[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", data[6:20])
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
if magic != b"CSC4" or stage != 4:
    bad.append("bad magic %r or stage %d (2: NewWindow failed)" % (magic, stage))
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

    for x in (100, 300, 500):
        expect(19, x, "black", "the line along the bottom of the menu bar")
        expect(10, x, "white", "the menu bar right of the title")
        expect(100, x, "black", "the window's content")
    if not any(pixel(y, x) == "black" for y in range(2, 18) for x in range(10, 60)):
        bad.append("no black pixel in the place of the title File")
    for y, x in ((330, 14), (340, 14), (330, 4)):
        expect(y, x, "white", "the erased square of the window")
    for y, x in ((341, 0), (341, 1), (340, 0)):
        expect(y, x, "black", "the screen's bottom left corner, outside its rounded rectangle")


def read_ppm(path):
    """width, height, rows of (r, g, b) bytes of a binary PPM (P6, maxval 255)"""
    data = open(path, "rb").read()
    fields, at = [], 0
    while len(fields) < 4:
        while data[at:at + 1].isspace():
            at += 1
        if data[at:at + 1] == b"#":
            at = data.index(b"\n", at) + 1
            continue
        end = at
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[at:end])
        at = end
    if fields[0] != b"P6" or fields[3] != b"255":
        raise ValueError("not a P6 PPM of maxval 255")
    return int(fields[1]), int(fields[2]), data[at + 1:]


if case == "menu":
    try:
        m2 = open(os.path.join(work, "CSCR4.m2"), "rb").read()
    except OSError:
        m2 = b""
    if len(m2) < RECORD:
        bad.append("CSCR4.m2 is %d bytes (the application did not get past MenuSelect)" % len(m2))
    else:
        stage2, = struct.unpack(">H", m2[4:6])
        select, downs = struct.unpack(">Ih", m2[20:26])
        if stage2 != 5 or downs != 1 or select != 0:
            bad.append("after MenuSelect: stage %d, %d mouse-downs in the menu bar, result 0x%08X (not 5, 1, 0)" % (stage2, downs, select))
    try:
        w, h, rgb = read_ppm(os.path.join(work, "held.ppm"))
    except (OSError, ValueError) as e:
        bad.append("no picture of the held menu: %s" % e)
    else:
        scale = h // 342
        if scale < 1 or w < 100 * scale:
            bad.append("the picture is %dx%d, not the 512x342 screen at a scale" % (w, h))
        else:
            def lum(y, x):
                o = ((y * scale) * w + x * scale) * 3
                return sum(rgb[o:o + 3])
            # the menu File: below the title (x from about 10), its items in rows 22 to 80 of the screen
            area = [(y, x) for y in range(24, 70) for x in range(25, 80)]
            white = sum(1 for y, x in area if lum(y, x) > 600)
            black = sum(1 for y, x in area if lum(y, x) < 150)
            if white < len(area) // 2 or black == 0:
                bad.append("while the menu File was held: %d of %d pixels of its place are white and %d black (the menu is not on top of the window)"
                           % (white, len(area), black))
            # the triangle of the fifth item, Sub, which has a submenu: left of the menu's outline, taller at its left side
            right = next((x for x in range(25, 400) if lum(85, x) < 150), 0)
            columns = [sum(1 for y in range(85, 99) if lum(y, x) < 150) for x in range(right - 16, right - 2)]
            drawn = [n for n in columns if n]
            if len(drawn) < 4 or drawn != sorted(drawn, reverse=True) or drawn[0] < drawn[-1] + 4:
                bad.append("no submenu triangle in the row of the item Sub: black pixels per column %s" % columns)
if bad:
    print("FAIL: cscreen4")
    for line in bad[:30]:
        print("  " + line)
    sys.exit(1)
print("PASS: cscreen4 (%s)" % case)
