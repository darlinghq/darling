#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window BitMap fixture winbits1: usage check_result.py RESULT.
With windows of the window system too, a window's portBits is the screen's BitMap with bounds that give the place of the screen in the
window (Inside Macintosh: Imaging With QuickDraw, "The GrafPort Record"), and MBarHeight is 20 (Inside Macintosh volume I, Menu Manager).
Prints PASS or FAIL lines."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, stage, window, same, row_bytes, screen_rb, mbar, top, left, bottom, right, gv, gh = struct.unpack(">4s6H4h2h", data)
    if magic != b"WBT1":
        bad.append("bad magic %r" % magic)
    if stage != 1 or window != 1:
        bad.append("no window was made")
    if same != 1:
        bad.append("portBits.baseAddr is not qd.screenBits.baseAddr")
    if row_bytes != screen_rb:
        bad.append("portBits.rowBytes is %d, the screen's is %d" % (row_bytes, screen_rb))
    if (gv, gh) != (60, 40):
        bad.append("LocalToGlobal gives %r, not (60, 40)" % ((gv, gh),))
    if (top, left, bottom, right) != (-60, -40, 420, 600):
        bad.append("portBits.bounds is %r, not the 640 x 480 screen's (-60, -40, 420, 600)" % ((top, left, bottom, right),))
    if mbar != 20:
        bad.append("MBarHeight is %d, not 20" % mbar)
if bad:
    print("FAIL: winbits1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: winbits1")
