#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the screenshots of the screen depth fixture depth24: usage check_shots.py DIR (p1.png to p3.png).
Phase 1 (4 bits): four blocks of 60 x 40 pixels that the program wrote into the main device's memory (indexes 1, 3, 6, 9 at x = 40, 140, 240, 340,
y = 100) are shown in the colors of the standard 16-color table (yellow, red, blue, dark green) and a window of 60 x 40 pixels at (40, 200) painted with
QuickDraw in the color of entry 2 is orange. Phase 2: the hardware table's entry 1 was set to red, so the first block is red. Phase 3 (2 bits):
indexes 1 and 2 at x = 40 and 140 are the grays 0xACACAC... and 0x555555, and the window, painted black, is black.
The screen can be shown at any scale from 1 to 4: the first block's size gives it and its top left corner the screen's origin."""
import sys

from PIL import Image

bad = []
d = sys.argv[1]
YELLOW = (0xFC, 0xF3, 0x05)
RED4 = (0xDD, 0x08, 0x06)
BLUE = (0, 0, 0xD4)
GREEN = (0, 0x64, 0x11)
ORANGE = (0xFF, 0x64, 0x02)


def load(name):
    return Image.open("%s/%s.png" % (d, name)).convert("RGB")


def near(a, b):
    return all(abs(x - y) <= 2 for x, y in zip(a, b))


# the origin and the scale, from the yellow block of phase 1
img1 = load("p1")
px = img1.load()
w, h = img1.size
xs, ys, count = [], [], 0
for y in range(h):
    for x in range(w):
        if near(px[x, y], YELLOW):
            xs.append(x)
            ys.append(y)
            count += 1
scale = None
ox = oy = 0
if count == 0:
    bad.append("p1: no yellow pixel (the first block of index 1)")
else:
    bw, bh = max(xs) + 1 - min(xs), max(ys) + 1 - min(ys)
    s = bw // 60
    if s not in (1, 2, 3, 4) or bw != 60 * s or bh != 40 * s or count < 0.98 * bw * bh:
        bad.append("p1: the yellow block is %dx%d with %d pixels, not 60x40 times a scale of 1 to 4 and solid" % (bw, bh, count))
    else:
        scale = s
        ox, oy = min(xs) - 40 * s, min(ys) - 100 * s


def at(img, x, y, want, what):
    """The pixel at the center of the block whose top left is (x, y) in screen coordinates"""
    cx, cy = ox + (x + 30) * scale, oy + (y + 20) * scale
    got = img.getpixel((cx, cy))
    if not near(got, want):
        bad.append("%s: the pixel at the center of %s is %s, not %s" % (what[0], what[1], got, want))


if scale:
    at(img1, 140, 100, RED4, ("p1", "block 2 (index 3)"))
    at(img1, 240, 100, BLUE, ("p1", "block 3 (index 6)"))
    at(img1, 340, 100, GREEN, ("p1", "block 4 (index 9)"))
    at(img1, 40, 200, ORANGE, ("p1", "the window painted with QuickDraw (entry 2)"))
    img2 = load("p2")
    at(img2, 40, 100, (255, 0, 0), ("p2", "block 1 after the hardware table changed"))
    at(img2, 140, 100, RED4, ("p2", "block 2 (unchanged)"))
    img3 = load("p3")
    at(img3, 40, 100, (0xAC, 0xAC, 0xAC), ("p3", "the 2-bit block of index 1"))
    at(img3, 140, 100, (0x55, 0x55, 0x55), ("p3", "the 2-bit block of index 2"))
    at(img3, 40, 200, (0, 0, 0), ("p3", "the window painted black"))
if bad:
    print("FAIL: depth24 screenshots")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: depth24 screenshots (colors of the 4-bit and 2-bit screens as presented)")
