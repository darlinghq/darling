#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the screenshots of the video driver fixture vdrv1: usage check_shots.py DIR [X Y WIDTH HEIGHT] (p1.png to p4.png).
With the place of the program's window on the host's screen given (a program that shares the screen), only that part of each screenshot is looked at.
The four blocks of 60 x 40 pixels that the program wrote into the main device's memory (entries 10 to 13, 100 pixels apart) are shown in
the colours of the hardware color table: phase 1 red, green, blue, orange; phase 2 (the table changed, the pixels not) yellow, cyan,
magenta, gray; phase 3 (a gamma table of zeros) none of them, black instead; phase 4 (the gamma table taken away) as phase 2.
The screen can be shown at any scale from 1 to 4: a block is 60 x 40 times the scale, and the blocks are 100 times the scale apart."""
import sys

from PIL import Image

PHASE1 = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 153, 0)]
PHASE2 = [(255, 255, 0), (0, 255, 255), (255, 0, 255), (128, 128, 128)]
bad = []


def components(px, w, h, color):
    """The solid areas of one color: (pixel count, bounding box) of each 8-connected area. A host that shows the program's screen in
    more than one surface (a window of the screen's own beside the program's window) has the color in each of them."""
    seen = set()
    found = []
    for y in range(h):
        for x in range(w):
            if px[x, y] != color or (x, y) in seen:
                continue
            stack, count, x0, y0, x1, y1 = [(x, y)], 0, x, y, x, y
            seen.add((x, y))
            while stack:
                cx, cy = stack.pop()
                count += 1
                x0, y0, x1, y1 = min(x0, cx), min(y0, cy), max(x1, cx), max(y1, cy)
                for nx in (cx - 1, cx, cx + 1):
                    for ny in (cy - 1, cy, cy + 1):
                        if 0 <= nx < w and 0 <= ny < h and (nx, ny) not in seen and px[nx, ny] == color:
                            seen.add((nx, ny))
                            stack.append((nx, ny))
            found.append((count, (x0, y0, x1 + 1, y1 + 1)))
    return found


def load(name):
    """The screenshot, cut to the window's place when the host gave one (a program that shares the screen: only what its window shows counts,
    not another surface of the host that shows the screen's memory)"""
    img = Image.open("%s/%s.png" % (sys.argv[1], name)).convert("RGB")
    if len(sys.argv) >= 6:
        x, y, w, h = (int(v) for v in sys.argv[2:6])
        img = img.crop((x, y, x + w, y + h))
    return img


def blocks(name, colors):
    img = load(name)
    px = img.load()
    w, h = img.size
    return img, [(color, components(px, w, h, color)) for color in colors]


def good_block(count, box):
    bw, bh = box[2] - box[0], box[3] - box[1]
    s = bw // 60
    return s in (1, 2, 3, 4) and bw == 60 * s and bh == 40 * s and count >= 0.98 * bw * bh and count <= bw * bh


def check_blocks(name, colors):
    img, found = blocks(name, colors)
    # one block of each color, 100 times the scale apart, all in the same surface of the host (the first color's block says where)
    lists = []
    for color, areas in found:
        ok = [(c, b) for c, b in areas if good_block(c, b)]
        if not ok:
            bad.append("%s: no solid 60x40 block (times a scale of 1 to 4) of %s on the screen (%s)" % (
                name, color, ["%dx%d with %d pixels" % (b[2] - b[0], b[3] - b[1], c) for c, b in areas][:3] or "no pixel"))
            return
        lists.append(ok)
    for c0, b0 in lists[0]:
        s = (b0[2] - b0[0]) // 60
        if all(any(b[0] - b0[0] == 100 * s * i and b[1] == b0[1] for c, b in lists[i]) for i in range(1, 4)):
            return
    bad.append("%s: no set of four blocks 100 pixels apart in one row" % name)


check_blocks("p1", PHASE1)
check_blocks("p2", PHASE2)
img3, found3 = blocks("p3", PHASE1 + PHASE2)
for color, areas in found3:
    if areas:
        bad.append("p3: %d pixels of %s with a gamma table of zeros" % (sum(c for c, b in areas), color))
px = img3.load()
w, h = img3.size
black = sum(1 for y in range(0, h, 4) for x in range(0, w, 4) if px[x, y] == (0, 0, 0))
if len(sys.argv) >= 6:
    # the window shows what is in the screen's memory, which is black as a whole (the strip above the window's content is the window system's)
    if black < 0.6 * (w // 4) * (h // 4):
        bad.append("p3: only %d%% of the window is black with a gamma table of zeros" % (100 * black // ((w // 4) * (h // 4))))
elif black < 0.3 * (w // 4) * (h // 4):
    bad.append("p3: only %d%% of the screenshot is black with a gamma table of zeros" % (100 * black // ((w // 4) * (h // 4))))
check_blocks("p4", PHASE2)
if bad:
    print("FAIL: vdrv1 screenshots")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: vdrv1 screenshots (hardware colors, recoloring, gamma)")
