#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the port pixel value fixture pmindex1: usage check_result.py RESULT DEPTH.
In a color port fgColor and bkColor are pixel values; an animated palette entry is drawn with its own number (Inside Macintosh: Imaging With
QuickDraw, "The CGrafPort Record"; Advanced Color Imaging, "Palette Manager"). A GrafPort has the color numbers there. Prints PASS or FAIL."""
import struct
import sys

depth = int(sys.argv[2])
name = "pmindex1 at %d bits" % depth
bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 128:
    bad.append("the result record is %d bytes, not 128 (the application did not reach its end)" % len(data))
else:
    magic, stage, got_depth = struct.unpack(">4sHH", data[:8])
    fg, fg_index, bk, bk_index, black, white, pm_bk, gp_fg, gp_bk, gp_red = struct.unpack(">10L", data[8:48])
    pm_fg = struct.unpack(">16L", data[48:112])
    screen = data[112:]
    if magic != b"PMI1":
        bad.append("bad magic %r" % magic)
    if stage != 5:
        bad.append("the application stopped at stage %d of 5" % stage)
    if got_depth != depth:
        bad.append("the window has %d bits a pixel" % got_depth)
    if fg != fg_index or bk != bk_index:
        bad.append("after RGBForeColor and RGBBackColor fgColor and bkColor are %d and %d, not the colors' indexes %d and %d" % (fg, bk, fg_index, bk_index))
    if black != (1 << depth) - 1 or white != 0:
        bad.append("after ForeColor(blackColor) and BackColor(whiteColor) they are %d and %d, not %d and 0" % (black, white, (1 << depth) - 1))
    if pm_bk != 5:
        bad.append("after PmBackColor(5) bkColor is %d, not 5" % pm_bk)
    # the first and the last entry of a device's table stay white and black
    entries = range(1, 15)
    if [pm_fg[i] for i in entries] != list(entries):
        bad.append("after PmForeColor(1..14) fgColor is %s" % [pm_fg[i] for i in entries])
    want = [i * 0x11 if depth == 4 else i for i in entries]
    if [screen[i] for i in entries] != want:
        bad.append("the window has the pixels %s, not %s" % ([screen[i] for i in entries], want))
    if (gp_fg, gp_bk, gp_red) != (33, 30, 205):
        bad.append("a GrafPort's fgColor and bkColor are %d and %d, and %d after ForeColor(redColor), not 33, 30 and 205" % (gp_fg, gp_bk, gp_red))
if bad:
    print("FAIL: " + name)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: " + name)
