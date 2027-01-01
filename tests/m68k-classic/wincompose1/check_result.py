#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window composition fixture wincompose1: usage check_result.py RESULT.
With windows of the window system too, what a window shows is in the screen's memory (Inside Macintosh: Imaging With QuickDraw, "The GrafPort
Record": a window's portBits is the screen's BitMap): QuickDraw's drawing in a window reads back through qd.screenBits, a value written there
replaces the window's pixel, and where a window in front went away the screen shows the window behind, which gets an update event for that
part (Inside Macintosh volume I, Window Manager). Prints PASS or FAIL lines."""
import struct
import sys

# the 4 bytes of black and of white at each depth (1 to 8 bits: indices of the standard tables, black last; 16 and 32 bits: xRGB)
COLOURS = {1: (0xFFFFFFFF, 0), 2: (0xFFFFFFFF, 0), 4: (0xFFFFFFFF, 0), 8: (0xFFFFFFFF, 0), 16: (0, 0x7FFF7FFF), 32: (0, 0x00FFFFFF)}


def is_white(value, depth):
    white = COLOURS[depth][1]
    return (value & 0x7FFF7FFF if depth == 16 else value & 0x00FFFFFF if depth == 32 else value) == white


def is_black(value, depth):
    black = COLOURS[depth][0]
    return (value & 0x7FFF7FFF if depth == 16 else value & 0x00FFFFFF if depth == 32 else value) == black


bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, stage, row_bytes, painted, erased, rewrite, front, uncovered, update = struct.unpack(">4sHHIIHIIH", data)
    depth = min(COLOURS, key=lambda d: abs(d - row_bytes * 8 / 640.0))
    if magic != b"WCP1":
        bad.append("bad magic %r" % magic)
    if stage != 7:
        bad.append("the application stopped at stage %d of 7" % stage)
    if stage >= 2 and not is_black(painted, depth):
        bad.append("the screen's memory under the painted window is %08x, not black (depth %d)" % (painted, depth))
    if stage >= 3 and not is_white(erased, depth):
        bad.append("the screen's memory under the erased window is %08x, not white" % erased)
    if stage >= 4 and rewrite != 1:
        bad.append("a black value written into the screen's memory where QuickDraw had erased is not the window's pixel")
    if stage >= 5 and not is_black(front, depth):
        bad.append("the screen's memory under the painted window in front is %08x, not black" % front)
    if stage >= 6 and not is_white(uncovered, depth):
        bad.append("the screen's memory where the window in front was is %08x, not the white of the window behind" % uncovered)
    if stage >= 7 and update != 1:
        bad.append("the window behind got no update event for what the window in front uncovered")
if bad:
    print("FAIL: wincompose1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wincompose1")
