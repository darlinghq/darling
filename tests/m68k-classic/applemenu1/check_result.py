#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the classic Apple menu fixture (applemenu1): usage check_result.py WORK [first|id128].
WORK has APPLE.m1 (see code1.s): the Apple menu as the program reads it back after AddResMenu(menu, 'DRVR'): two items, its "About"
item and a separator (there are no desk accessories). APPLE.m2 is written after MenuSelect, and held.ppm is the picture of the screen's
window (at scale 2) of the bar with no menu down (bar.ppm: the Apple menu's title shows Darling's own logo, the system font's character $14,
not a missing-glyph box) and while the Apple menu was held down over a black window, held-file.ppm while the File menu (ID 2 or 128) was: each menu
shows the program's items only, so below them the window stays black (no Services, Hide, Show All or Quit items of an application
menu, which a Carbon application's menu of ID 128, or else its first menu, gets). Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
case = sys.argv[2] if len(sys.argv) > 2 else "id128"
RECORD = 80
bad = []


def record(name):
    try:
        data = open(os.path.join(work, name), "rb").read()
    except OSError:
        data = b""
    return data if len(data) >= RECORD else None


def pstring(data, at):
    n = min(data[at], 31)
    return data[at + 1:at + 1 + n].decode("mac_roman")


m1 = record("APPLE.m1")
if m1 is None:
    print("FAIL: applemenu1\n  APPLE.m1 is missing or short (the application did not get that far)")
    sys.exit(1)
magic, stage, count = struct.unpack(">4sHH", m1[:8])
if magic != b"APM1" or stage != 4:
    bad.append("bad magic %r or stage %d (1: NewMenu failed, 3: NewWindow failed)" % (magic, stage))
item1, item2 = pstring(m1, 16), pstring(m1, 48)
if count != 2 or item1 != "About applemenu1..." or item2 != "-":
    bad.append("the Apple menu after AddResMenu: %d items, %r and %r (not 2, 'About applemenu1...' and '-')" % (count, item1, item2))

m2 = record("APPLE.m2")
if case == "hostfont":
    pass    # no mouse input in this case: the program times out of its wait for a mouse-down
elif m2 is None:
    bad.append("APPLE.m2 is missing (the application did not get past MenuSelect)")
else:
    stage2, = struct.unpack(">H", m2[4:6])
    select, downs = struct.unpack(">Ih", m2[8:14])
    if stage2 != 5 or downs != 1 or select != 0:
        bad.append("after MenuSelect: stage %d, %d mouse-downs in the menu bar, result 0x%08X (not 5, 1, 0)" % (stage2, downs, select))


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


def check_menu(picture, name, left, right, items):
    """the menu that was down in the picture: its first item is white in rows 23 to 35 between left and right, and from row 70 down the
    black window is there: the menu has the program's items only (an application menu's system items would go on to about row 160)"""
    try:
        w, h, rgb = read_ppm(os.path.join(work, picture))
    except (OSError, ValueError) as e:
        bad.append("no picture of the %s menu held down: %s" % (name, e))
        return
    scale = h // 342
    if scale < 1 or w < 200 * scale:
        bad.append("the picture %s is %dx%d, not the 512x342 screen at a scale" % (picture, w, h))
        return

    def lum(y, x):
        o = ((y * scale) * w + x * scale) * 3
        return sum(rgb[o:o + 3])
    top = [(y, x) for y in range(23, 36) for x in range(left, right)]
    white = sum(1 for y, x in top if lum(y, x) > 600)
    if white < len(top) // 2:
        bad.append("while the %s menu was held: %d of %d pixels of its first item's place are white (the menu is not down)" % (name, white, len(top)))
    below = [(y, x) for y in range(70, 170) for x in range(left, right)]
    black = sum(1 for y, x in below if lum(y, x) < 150)
    if black < len(below) * 9 // 10:
        bad.append("while the %s menu was held: only %d of %d pixels below its %s are the black window (the menu has more items)"
                   % (name, black, len(below), items))


LOGO = ["....###....",
        "...#####...",
        ".#########.",
        ".#.......#.",
        ".#.#####.#.",
        ".#.#####.#.",
        ".#.#####.#.",
        ".#.......#.",
        ".#.......#.",
        "###########",
        "###.....###"]


def check_title(picture):
    """the Apple menu's title in the bar with no menu down: the 11 by 11 pixels of the logo (the system font's $14; PROVENANCE.md FONT-1)
    at x 22, y 3 (the bar's first title, 21 pixels in from the left, the baseline at row 14), the pixels around it white"""
    try:
        w, h, rgb = read_ppm(os.path.join(work, picture))
    except (OSError, ValueError) as e:
        bad.append("no picture of the bar with no menu down: %s" % e)
        return
    scale = h // 342
    if scale < 1 or w < 200 * scale:
        bad.append("the picture %s is %dx%d, not the 512x342 screen at a scale" % (picture, w, h))
        return
    wrong = []
    for y in range(2, 16):
        for x in range(20, 35):
            o = ((y * scale) * w + x * scale) * 3
            ink = sum(rgb[o:o + 3]) < 384
            want = 0 <= y - 3 < len(LOGO) and 0 <= x - 22 < 11 and LOGO[y - 3][x - 22] == "#"
            if ink != want:
                wrong.append((x, y))
    if wrong:
        bad.append("the Apple menu's title is not Darling's logo: %d of %d pixels differ, such as %s" % (len(wrong), 14 * 15, wrong[:6]))


def check_host_title(picture):
    """the Apple menu's title in the strip of the menu bar above the program's black window,
    in the host's font: the first ink in the strip is a logo as high as it is wide, whose 11 by 11 cells (the rows of LOGO) are ink or
    not at their centres, not the missing-glyph box of the font (a narrow, tall outline)"""
    try:
        w, h, rgb = read_ppm(os.path.join(work, picture))
    except (OSError, ValueError) as e:
        bad.append("no picture of the display: %s" % e)
        return

    def pixel(y, x):
        o = (y * w + x) * 3
        return rgb[o], rgb[o + 1], rgb[o + 2]
    # the black content of the window: the first row with 200 black pixels in a row under white ones (the strip's). The display around
    # the window can be black too (an X server without a desktop)
    def edge():
        for y in range(22, h):
            run = 0
            for x in range(w):
                run = run + 1 if pixel(y, x) == (0, 0, 0) and sum(pixel(y - 1, x)) >= 600 else 0
                if run == 200:
                    return y, x - 199
        return None
    found = edge()
    if not found:
        bad.append("no black window under a menu strip in the picture of the display")
        return
    top, left = found
    # the strip is the rows above it: the ink (dark pixels) of the first title, in the 22 rows above and 80 columns right of the window's corner
    ink = [(y, x) for y in range(top - 22, top) for x in range(left, left + 80) if sum(pixel(y, x)) < 300]
    if not ink:
        bad.append("no ink in the menu strip above the window (the window is at %d,%d)" % (left, top))
        return
    first = min(x for y, x in ink)
    run = first
    while any(sum(pixel(y, run + 1)) < 300 for y in range(top - 22, top)):
        run += 1
    cells = [(y, x) for y, x in ink if first <= x <= run]
    y0, y1 = min(y for y, x in cells), max(y for y, x in cells)
    width, height = run - first + 1, y1 - y0 + 1
    if width != height or width < 11:
        bad.append("the Apple menu's title is %dx%d pixels of ink, not a square logo of 11 pixels or more (a missing-glyph box is narrow and tall)"
                   % (width, height))
        return
    ink_set = set(cells)
    wrong = []
    for row in range(11):
        for column in range(11):
            y = y0 + (2 * row + 1) * height // 22
            x = first + (2 * column + 1) * width // 22
            if ((y, x) in ink_set) != (LOGO[row][column] == "#"):
                wrong.append((column, row))
    if wrong:
        bad.append("the Apple menu's title is not Darling's logo: %d of 121 cells differ, such as %s" % (len(wrong), wrong[:6]))


if case == "hostfont":
    check_host_title("hostbar.ppm")
else:
    check_title("bar.ppm")
    # the Apple menu (ID 1) below its title at the left of the bar, and the File menu (ID 2 or 128) below its title
    check_menu("held.ppm", "Apple", 20, 90, "two items")
    check_menu("held-file.ppm", "File", 55, 120, "item")
if bad:
    print("FAIL: applemenu1 (%s)" % case)
    for line in bad[:30]:
        print("  " + line)
    sys.exit(1)
print("PASS: applemenu1 (%s)" % case)
