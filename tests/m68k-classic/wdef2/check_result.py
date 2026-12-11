#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the window definition drawing fixture (wdef2): usage check_result.py WORK [input].
WORK has WDEF2.r1 and, with "input", WDEF2.r2 (see code1.s). Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
with_input = len(sys.argv) > 2 and sys.argv[2] == "input"
R1 = 116
IN_DESK, IN_CONTENT, IN_DRAG, IN_GO_AWAY, IN_ZOOM_OUT = 0, 3, 4, 6, 8
bad = []


def read(name, size):
    try:
        data = open(os.path.join(work, name), "rb").read()
    except OSError:
        data = b""
    if len(data) < size:
        print("FAIL: wdef2\n  %s is %d bytes (the application did not get that far)" % (name, len(data)))
        sys.exit(1)
    return data


p1 = read("WDEF2.r1", R1)
magic, stage = struct.unpack(">4sH", p1[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", p1[6:20])
A, B = struct.unpack(">2I", p1[20:28])
scratch = p1[28:40]
struc = struct.unpack(">4h", p1[40:48])
cont = struct.unpack(">4h", p1[48:56])
finds = [struct.unpack(">hI", p1[56 + 6 * i:62 + 6 * i]) for i in range(7)]
wmgr = struct.unpack(">h", p1[98:100])[0]
pmb = struct.unpack(">4h", p1[108:116])
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
if magic != b"WDF2" or stage != 4:
    bad.append("bad magic %r or stage %d, not 4" % (magic, stage))
if (A, B) == (0, 0) or 0 in (A, B):
    bad.append("NewWindow with the application's WDEF 128 gave NIL")
names = {A: "A", B: "B", 0: "NIL"}

# the definition's messages: wDraw, wHit, wCalcRgns, wNew, wDispose, wGrow, wDrawGIcon
draw, hit, calc, new, dispose, grow, gicon = scratch[:7]
if new != 2:
    bad.append("the definition got wNew %d times, not 2" % new)
if calc < 2:
    bad.append("the definition got wCalcRgns %d times, not at least 2 (once for each window)" % calc)
if draw < 2:
    bad.append("the definition got wDraw %d times, not at least 2" % draw)
if hit < 6:
    bad.append("the definition got wHit %d times, not at least 6 (once for each FindWindow in a structure)" % hit)
if gicon < 1:
    bad.append("DrawGrowIcon: the definition got wDrawGIcon %d times, not 1" % gicon)
# the structure and content of A: content (70, 60, 150, 260), the frame 20 above and 3 on the other sides
if cont != (70, 60, 150, 260):
    bad.append("A's contRgn bounds are %s, not (70, 60, 150, 260)" % (cont,))
if struc != (50, 57, 153, 263):
    bad.append("A's strucRgn bounds are %s, not (50, 57, 153, 263): the regions wCalcRgns calculated" % (struc,))
if (top, left, bottom, right) != (0, 0, 342, 512):
    bad.append("screenBits.bounds are %s, not the 512 by 342 screen (0, 0, 342, 512)" % ((top, left, bottom, right),))
# A's port is the display's memory (Imaging With QuickDraw, "The PixMap Record"): its bounds are the screen's rectangle in A's local
# coordinates, which start at minus A's global origin (70, 60)
if pmb != (-70, -60, 342 - 70, 512 - 60):
    bad.append("the bounds of the pixel map of A's port are %s, not (-70, -60, 272, 452): minus A's global origin, the screen's size" % (pmb,))
if wmgr != 3:
    bad.append("the Window Manager port: its pixels are the screen's (%s) and the definition drew in it (%s)"
               % ("yes" if wmgr & 1 else "no", "yes" if wmgr & 2 else "no"))

expected = [(IN_DRAG, A, "A's title bar"), (IN_GO_AWAY, A, "A's close box"), (IN_ZOOM_OUT, A, "A's zoom box"),
            (IN_CONTENT, A, "A's content"), (IN_DESK, 0, "the desk"), (IN_CONTENT, B, "B's content"),
            (IN_DESK, 0, "the frame below A's content, where wHit says no part")]
for i, (part, win, what) in enumerate(expected):
    if finds[i] != (part, win):
        bad.append("FindWindow at %s gives part %d window %s, not part %d window %s" %
                   (what, finds[i][0], names.get(finds[i][1], hex(finds[i][1])), part, names[win]))

pixels = p1[R1:]
if row_bytes == 0 or len(pixels) < row_bytes * height:
    bad.append("the screen's pixels are %d bytes, not %d" % (len(pixels), row_bytes * height))
else:
    depth = row_bytes * 8 // width

    def pixel(y, x):
        if depth == 1:
            return "black" if pixels[y * row_bytes + x // 8] & (0x80 >> (x % 8)) else "white"
        if depth == 8:
            return {0: "white", 255: "black"}.get(pixels[y * row_bytes + x], "index")
        if depth == 32:
            v = pixels[y * row_bytes + 4 * x + 1:y * row_bytes + 4 * x + 4]
            return {b"\0\0\0": "black", b"\xff\xff\xff": "white"}.get(bytes(v), v.hex())
        return "depth %d" % depth

    def desk(y, x):
        return "black" if (x + y) % 2 == 0 else "white"

    def expect(y, x, colour, what):
        got = pixel(y, x)
        if got != colour:
            bad.append("the screen at (%d, %d), %s, is %s, not %s" % (y, x, what, got, colour))

    expect(60, 100, "black", "A's title bar, painted by the definition (not a frame of ours)")
    expect(51, 100, "black", "A's title bar, near its top")
    expect(100, 57, "black", "the left edge of A's outline")
    expect(152, 100, "black", "the bottom of A's outline")
    expect(90, 262, "black", "the right edge of A's outline")
    expect(100, 150, "white", "A's content, copied over the frame")
    expect(100, 58, desk(100, 58), "inside A's structure, beside the content, where the definition draws nothing (the desk shows)")
    expect(49, 100, desk(49, 100), "the desk above A's structure")
    expect(300, 40, desk(300, 40), "the desk")
    # the size box of B (content (120, 200, 220, 420)): the 8 by 8 square the definition painted in B's port
    expect(216, 416, "black", "B's size box square, drawn by wDrawGIcon in B's port")
    expect(210, 410, "white", "B's content above the size box square")

if with_input:
    r2 = read("WDEF2.r2", 8)
    downs, part, goaway, hilite = struct.unpack(">4h", r2[:8])
    if downs != 1 or part != IN_GO_AWAY:
        bad.append("the mouse-down: %d of them, in part %d, not 1 in the close box (%d)" % (downs, part, IN_GO_AWAY))
    if goaway >> 8 != 1:
        bad.append("TrackGoAway gave 0x%04X, not TRUE" % (goaway & 0xFFFF))
    if hilite < 2:
        bad.append("TrackGoAway: the definition got %d highlight draws (wDraw with a part), not 2 (on and off)" % hilite)
if bad:
    print("FAIL: wdef2")
    for line in bad[:30]:
        print("  " + line)
    sys.exit(1)
print("PASS: wdef2%s" % (" (with the mouse)" if with_input else ""))
