#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the classic screen menu bar fixture (cscreen3): usage check_result.py WORK [input].
WORK has CSCR3.m1 to CSCR3.m4 (see code1.s); with "input" the mouse chose Close from the File menu. Prints PASS or FAIL lines and
exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
with_input = len(sys.argv) > 2 and sys.argv[2] == "input"
RECORD = 36
bad = []


def read(name):
    try:
        data = open(os.path.join(work, name), "rb").read()
    except OSError:
        data = b""
    if len(data) < RECORD:
        print("FAIL: cscreen3\n  %s is %d bytes (the application did not get that far)" % (name, len(data)))
        sys.exit(1)
    return data


snaps = [read("CSCR3.m%d" % i) for i in (1, 2, 3, 4)]
last = snaps[3]
magic, stage = struct.unpack(">4sH", last[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", last[6:20])
mbar, find, select, key, downs = struct.unpack(">hhIIh", last[20:34])
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
if magic != b"CSC3" or stage != 5:
    bad.append("bad magic %r or stage %d" % (magic, stage))
if mbar != 20:
    bad.append("MBarHeight is %d, not 20" % mbar)
if find != 1:
    bad.append("FindWindow at (5, 30) gives part %d, not inMenuBar" % find)
if key != (128 << 16 | 4):
    bad.append("MenuKey('q') gives 0x%08X, not menu 128 item 4" % key)
if with_input:
    if downs != 1 or select != (128 << 16 | 2):
        bad.append("MenuSelect gave 0x%08X after %d mouse-downs in the menu bar, not menu 128 item 2 (Close)" % (select, downs))


def pixel_of(data):
    pixels = data[RECORD:]
    if row_bytes == 0 or len(pixels) < row_bytes * height:
        bad.append("the screen's pixels are %d bytes, not %d" % (len(pixels), row_bytes * height))
        return None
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
    return pixel


def expect(pixel, when, y, x, colour, what):
    got = pixel(y, x)
    if got != colour:
        bad.append("%s: the screen at (%d, %d), %s, is %s, not %s" % (when, y, x, what, got, colour))


def desk(y, x):
    return "black" if (x + y) % 2 == 0 else "white"


p = [pixel_of(d) for d in snaps]
if all(p):
    when = "the menu bar drawn"
    for x in (100, 300, 500):
        expect(p[0], when, 19, x, "black", "the line along the bottom of the menu bar")
        expect(p[0], when, 10, x, "white", "the menu bar right of the titles")
    if not any(p[0](y, x) == "black" for y in range(2, 18) for x in range(10, 60)):
        bad.append("%s: no black pixel in the place of the title File" % when)
    for y in range(24, 28):
        for x in range(30, 34):
            expect(p[0], when, y, x, desk(y, x), "the desk under the menu bar")
    if with_input:
        when = "after MenuSelect"
        expect(p[1], when, 10, 12, "black", "the highlighted title File")
        for y in range(36, 40):
            for x in range(30, 34):
                expect(p[1], when, y, x, desk(y, x), "the desk where the menu was")
    when = "after FlashMenuBar(0)"
    expect(p[2], when, 10, 300, "black", "the inverted menu bar")
    expect(p[2], when, 19, 300, "white", "the inverted line of the menu bar")
    when = "after FlashMenuBar(0) again and HiliteMenu(0)"
    expect(p[3], when, 10, 300, "white", "the menu bar")
    expect(p[3], when, 19, 300, "black", "the line along the bottom of the menu bar")
    expect(p[3], when, 10, 12, "white", "the title File, no longer highlighted")
if bad:
    print("FAIL: cscreen3")
    for line in bad[:30]:
        print("  " + line)
    sys.exit(1)
print("PASS: cscreen3%s" % (" (with the mouse)" if with_input else ""))
