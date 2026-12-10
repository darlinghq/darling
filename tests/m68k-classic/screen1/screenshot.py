#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Takes a screenshot of the session (x11: import of the root window of $DISPLAY; wayland: grim on $WAYLAND_DISPLAY) and checks what the
1-bit screen fixture put on the screen: a black block of 64 x 40 pixels at (80,100) (written straight into the screen's bits), a black
block of 32 x 16 pixels at (304,200) with a white one of 32 x 16 below it (CopyBits from the application's own image), white around.
Prints 'ok ...' or a sentence on failure."""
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
px = img.load()


def frac(x0, y0, w, h, color):
    n = sum(1 for y in range(y0, y0 + h) for x in range(x0, x0 + w) if px[x, y] == color)
    return n / float(w * h)


BLACK, WHITE = (0, 0, 0), (255, 255, 255)
checks = [("direct block", 80, 100, 64, 40, BLACK), ("copied black rows", 304, 200, 32, 16, BLACK),
          ("copied white rows", 304, 216, 32, 16, WHITE), ("white above the direct block", 80, 60, 64, 30, WHITE),
          ("white beside the copy", 360, 200, 6, 32, WHITE)]
bad = []
for name, x, y, w, h, color in checks:
    f = frac(x, y, w, h, color)
    if f < 0.98:
        bad.append("%s: %.0f%% of the pixels are %s" % (name, f * 100, color))
if bad:
    print("; ".join(bad) + " (%s)" % out)
else:
    print("ok: the direct block and the copied image are on the %dx%d screen" % img.size)
