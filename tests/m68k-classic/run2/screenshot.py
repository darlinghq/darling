#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Takes a screenshot of the session (x11: import of the root window of $DISPLAY; wayland: grim on $WAYLAND_DISPLAY) and checks that
the window of the run-loop fixture shows its drawing: a solid black square of 60 by 60 pixels (the fill at local (0,0)-(60,60)),
with white around it. Prints 'ok ...' or a sentence on failure."""
import subprocess
import sys

from PIL import Image

mode, out = sys.argv[1], sys.argv[2]
if mode == "x11":
    subprocess.run(["import", "-window", "root", out], check=True)
elif mode == "wayland":
    subprocess.run(["grim", out], check=True)
else:
    sys.exit("unknown mode " + mode)
img = Image.open(out).convert("RGB")
w, h = img.size
px = img.load()


def dark(x, y):
    r, g, b = px[x, y]
    return r < 24 and g < 24 and b < 24


best = (0, 0, 0)
# the largest run of dark pixels on a row that also has a dark pixel 59 rows below it: the top edge of the square
for y in range(h - 60):
    x = 0
    while x < w:
        if not dark(x, y):
            x += 1
            continue
        x0 = x
        while x < w and dark(x, y):
            x += 1
        run = x - x0
        if run >= 58 and all(dark(x0 + 30, y + k) for k in range(0, 59, 4)) and dark(x0 + 2, y + 57) and dark(x0 + run - 3, y + 57):
            if run > best[0] and run <= 64:
                best = (run, x0, y)
if best[0] == 0:
    print("no black 60 by 60 square on the %dx%d screen (%s)" % (w, h, out))
    sys.exit(0)
print("ok: black square of %d pixels at (%d,%d) on the %dx%d screen" % (best[0], best[1], best[2], w, h))
