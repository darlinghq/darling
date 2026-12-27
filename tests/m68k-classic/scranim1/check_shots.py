#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the screenshots of the palette animation fixture scranim1: usage check_shots.py DIR [classic|windows] (p1.png, p2.png).
The program wrote three blocks of 60 x 40 pixels of the animated entry: A at (40, 100) and B at (320, 170) into the main device's memory, C at
(140, 100) through its window's pixel map, outside the window (whose content is (150, 300) to (250, 400)). In p1 the entry is red, in p2 green.
With the classic screen all three show the entry's color; with windows of the window system only B, inside the window, can be seen. The
screen can be shown at any scale from 1 to 4: the topmost and leftmost red block's size gives it, its corner the screen's origin."""
import sys

from PIL import Image

bad = []
d = sys.argv[1]
mode = sys.argv[2] if len(sys.argv) > 2 else "classic"
RED = (255, 0, 0)
GREEN = (0, 255, 0)
BLOCKS = {"A": (40, 100), "B": (320, 170), "C": (140, 100)}
first = "A" if mode == "classic" else "B"


def load(name):
    return Image.open("%s/%s.png" % (d, name)).convert("RGB")


def near(a, b):
    return all(abs(x - y) <= 2 for x, y in zip(a, b))


img1 = load("p1")
px = img1.load()
w, h = img1.size
reds = [(x, y) for y in range(h) for x in range(w) if near(px[x, y], RED)]
scale = None
if not reds:
    bad.append("p1: no red pixel (no block shows the animated entry)")
else:
    top = min(y for _, y in reds)
    left = min(x for x, y in reds if y == top)
    run = 0
    while left + run < w and near(px[left + run, top], RED):
        run += 1
    s = run // 60
    if s not in (1, 2, 3, 4) or run != 60 * s:
        bad.append("p1: the first red block's top row is %d pixels, not 60 times a scale of 1 to 4" % run)
    else:
        scale = s
        ox, oy = left - BLOCKS[first][0] * s, top - BLOCKS[first][1] * s


def at(img, name, want, what):
    x, y = BLOCKS[name]
    cx, cy = ox + (x + 30) * scale, oy + (y + 20) * scale
    if not (0 <= cx < img.size[0] and 0 <= cy < img.size[1]):
        bad.append("%s: block %s is off the screenshot" % (what, name))
        return
    got = img.getpixel((cx, cy))
    if not near(got, want):
        bad.append("%s: the center of block %s is %s, not %s" % (what, name, got, want))


if scale:
    img2 = load("p2")
    for name in (("A", "B", "C") if mode == "classic" else ("B",)):
        at(img1, name, RED, "p1")
        at(img2, name, GREEN, "p2")
if bad:
    print("FAIL: scranim1 screenshots (%s)" % mode)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: scranim1 screenshots (%s: the written pixels show the animated colors)" % mode)
