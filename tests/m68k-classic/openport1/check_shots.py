#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the screenshot p1.png of the new-port fixture openport1: usage check_shots.py DIR.
The classic screen is shown at scale 1. The program painted two black rectangles of 60 by 40 pixels on the screen, one through the port of OpenPort at
(40, 100) and one through the port of OpenCPort at (140, 100), over the gray desk. Rows of at least 60 black pixels do not occur on the desk, whose pattern is
dithered: the first such rows give the first rectangle and with it the screen's origin; the second must be 100 pixels to the right of it, both solid."""
import sys

from PIL import Image

BLACK = (0, 0, 0)
img = Image.open("%s/p1.png" % sys.argv[1]).convert("RGB")
w, h = img.size
data = img.tobytes()
black = [[data[(y * w + x) * 3:(y * w + x) * 3 + 3] == b"\0\0\0" for x in range(w)] for y in range(h)]
bad = []


def block_at(x0, y0):
    """The number of black pixels in the 60 by 40 block whose top left is (x0, y0)"""
    if x0 < 0 or y0 < 0 or x0 + 60 > w or y0 + 40 > h:
        return 0
    return sum(sum(black[y][x0:x0 + 60]) for y in range(y0, y0 + 40))


def exact_at(x0, y0):
    """Whether the block at (x0, y0) is solid black and the rows and columns around it are not (the root window of the X server and the screen's
    corners are black too, but are not a 60 by 40 block; the dithered desk beside it has white pixels in every row and column)"""
    if block_at(x0, y0) != 2400:
        return False
    sides = [
        [black[y][x0 - 1] for y in range(y0, y0 + 40)] if x0 > 0 else [False],
        [black[y][x0 + 60] for y in range(y0, y0 + 40)] if x0 + 60 < w else [False],
        black[y0 - 1][x0:x0 + 60] if y0 > 0 else [False],
        black[y0 + 40][x0:x0 + 60] if y0 + 40 < h else [False],
    ]
    return all(not all(side) for side in sides)


# the first such block, which is the rectangle that the port of OpenPort painted
first = None
for y in range(h - 40):
    run = 0
    for x in range(w):
        run = run + 1 if black[y][x] else 0
        if run >= 60 and exact_at(x - 59, y):
            first = (x - 59, y)
            break
    if first:
        break
if first is None:
    bad.append("no black rectangle on the screen: the port of OpenPort did not draw into it")
else:
    left, top = first
    if not exact_at(left + 100, top):
        bad.append("no rectangle of 60 by 40 black pixels at (%d, %d), 100 pixels to the right of the first: the port of OpenCPort did not draw into the screen"
                   % (left + 100, top))
if bad:
    print("FAIL: openport1 screenshot")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: openport1 screenshot (both rectangles are on the screen)")
