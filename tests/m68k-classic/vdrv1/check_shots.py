#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the screenshots of the video driver fixture vdrv1: usage check_shots.py DIR (p1.png to p4.png).
The four blocks of 60 x 40 pixels that the program wrote into the main device's memory (entries 10 to 13, 100 pixels apart) are shown in
the colours of the hardware color table: phase 1 red, green, blue, orange; phase 2 (the table changed, the pixels not) yellow, cyan,
magenta, gray; phase 3 (a gamma table of zeros) none of them, black instead; phase 4 (the gamma table taken away) as phase 2.
The screen can be shown at any scale from 1 to 4: a block is 60 x 40 times the scale, and the blocks are 100 times the scale apart."""
import sys

from PIL import Image

PHASE1 = [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 153, 0)]
PHASE2 = [(255, 255, 0), (0, 255, 255), (255, 0, 255), (128, 128, 128)]
bad = []


def blocks(name, colors):
    img = Image.open("%s/%s.png" % (sys.argv[1], name)).convert("RGB")
    px = img.load()
    w, h = img.size
    boxes = []
    for color in colors:
        xs, ys, count = [], [], 0
        for y in range(h):
            for x in range(w):
                if px[x, y] == color:
                    xs.append(x)
                    ys.append(y)
                    count += 1
        boxes.append((color, count, (min(xs), min(ys), max(xs) + 1, max(ys) + 1) if count else None))
    return img, boxes


def check_blocks(name, colors):
    img, boxes = blocks(name, colors)
    scale = None
    for color, count, box in boxes:
        if box is None:
            bad.append("%s: no pixel of %s on the screen" % (name, color))
            continue
        bw, bh = box[2] - box[0], box[3] - box[1]
        s = bw // 60
        if s not in (1, 2, 3, 4) or bw != 60 * s or bh != 40 * s or count < 0.98 * bw * bh or count > bw * bh:
            bad.append("%s: the %s block is %dx%d with %d pixels, not 60x40 times a scale of 1 to 4 and solid" % (name, color, bw, bh, count))
            continue
        scale = scale or s
    if scale:
        xs = [b[2][0] for b in boxes if b[2]]
        if len(xs) == 4 and [x - xs[0] for x in xs] != [0, 100 * scale, 200 * scale, 300 * scale]:
            bad.append("%s: the blocks are at x = %s, not 100 pixels apart at scale %d" % (name, xs, scale))


check_blocks("p1", PHASE1)
check_blocks("p2", PHASE2)
img3, boxes3 = blocks("p3", PHASE1 + PHASE2)
for color, count, box in boxes3:
    if count:
        bad.append("p3: %d pixels of %s with a gamma table of zeros" % (count, color))
px = img3.load()
w, h = img3.size
black = sum(1 for y in range(0, h, 4) for x in range(0, w, 4) if px[x, y] == (0, 0, 0))
if black < 0.3 * (w // 4) * (h // 4):
    bad.append("p3: only %d%% of the screenshot is black with a gamma table of zeros" % (100 * black // ((w // 4) * (h // 4))))
check_blocks("p4", PHASE2)
if bad:
    print("FAIL: vdrv1 screenshots")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: vdrv1 screenshots (hardware colors, recoloring, gamma)")
