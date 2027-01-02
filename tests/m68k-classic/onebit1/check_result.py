#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the one-bit colors fixture.

Each test copied a row of eight black (or white) source bits with srcCopy into a one-bit BitMap, so the destination byte is the
foreground (or background) color on a black-and-white map: 0xFF black, 0x00 white.
Imaging With QuickDraw, "ForeColor": all nonwhite colors appear as black on black-and-white screens; the RGB colors are drawn as the
nearer of black and white."""
import struct
import sys

WANT = [
    (0xFF, "ForeColor(redColor) is black"),
    (0xFF, "ForeColor(yellowColor) is black (every nonwhite color is)"),
    (0xFF, "RGBForeColor of a quarter gray is black"),
    (0x00, "RGBForeColor of three quarters gray is white"),
    (0x00, "ForeColor(whiteColor) is white"),
    (0xFF, "BackColor(redColor) is black"),
    (0xFF, "RGBBackColor of red is black"),
]
path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 16:
    bad.append("the result record is %d bytes, not 16" % len(data))
else:
    stage, = struct.unpack(">H", data[4:6])
    if data[:4] != bytes.fromhex("4f424931"):
        bad.append("bad magic %r" % data[:4])
    if stage != 1:
        bad.append("the tests were not all run")
    for i, (value, what) in enumerate(WANT):
        got = data[8 + i]
        if got != value:
            bad.append("%s: byte 0x%02X, not 0x%02X" % (what, got, value))
if bad:
    print("FAIL: onebit1")
    for item in bad:
        print("  " + item)
    sys.exit(1)
print("PASS: onebit1")
