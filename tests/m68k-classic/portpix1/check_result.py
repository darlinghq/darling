#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the port pixel map fixture portpix1: usage check_result.py RESULT.
A CGrafPort draws into the pixel map that its portPixMap field leads to, so a program that points that map at memory of its own, or stores a handle
to another pixel map in the field, gets the drawing there and the screen stays as it was (Inside Macintosh: Imaging With QuickDraw, "OpenCPort" and
"The Color Graphics Port"). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 16:
    bad.append("the result record is %d bytes, not 16 (the application did not reach its end)" % len(data))
else:
    magic, stage, depth, a_in, a_out, before, after, b_in, b_out, a_still, _pad = struct.unpack(">4sHH8B", data)
    if magic != b"CPT1":
        bad.append("bad magic %r" % magic)
    if stage != 4:
        bad.append("the application stopped at stage %d of 4" % stage)
    if depth != 8:
        bad.append("the screen is %d bits deep, not 8" % depth)
    # black is index 255 of the 8-bit colour table; the images start as zeroes
    if a_in != 0xFF:
        bad.append("the image the pixel map was pointed at has %d inside the rectangle, not 255" % a_in)
    if a_out != 0:
        bad.append("that image has %d outside the rectangle, not 0" % a_out)
    if before != 42:
        bad.append("the screen could not be written: %d" % before)
    if after != before:
        bad.append("the screen changed from %d to %d while the port drew offscreen" % (before, after))
    if b_in != 0xFF:
        bad.append("the image of the program's own pixel map has %d inside the rectangle, not 255" % b_in)
    if b_out != 0:
        bad.append("that image has %d outside the rectangle, not 0" % b_out)
    if a_still != 0:
        bad.append("the first image was drawn into (%d) after portPixMap named another map" % a_still)
if bad:
    print("FAIL: portpix1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: portpix1")
