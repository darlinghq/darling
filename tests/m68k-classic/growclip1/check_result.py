#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the grow icon clipping fixture: DrawGrowIcon draws in the window's port, so the port's clip region limits it (Inside Macintosh
volume I, DrawGrowIcon: a program clips to the 15 by 15 corner to get the size box without the scroll bar lines)."""
import struct
import sys

WANT = [
    (0, "right scroll bar line not drawn when clipped to the size box"),
    (0, "bottom scroll bar line not drawn when clipped to the size box"),
    (1, "size box drawn when clipped to it"),
    (1, "right scroll bar line drawn with the whole port as clip"),
    (1, "bottom scroll bar line drawn with the whole port as clip"),
]
path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 12:
    bad.append("the result record is %d bytes, not 12" % len(data))
else:
    if data[:4] != b"GIC1" or struct.unpack(">H", data[4:6])[0] != 1:
        bad.append("the tests were not all run")
    for i, (value, what) in enumerate(WANT):
        if data[6 + i] != value:
            bad.append("%s: pixel is %d, not %d" % (what, data[6 + i], value))
    if data[11] != 1:
        bad.append("DrawGrowIcon changed the clip region")
if bad:
    print("FAIL: growclip1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: growclip1")
