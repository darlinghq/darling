#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the port region fixture portrgn1: usage check_result.py RESULT.
The visRgn and clipRgn of a port that OpenPort or OpenCPort made are region handles (Inside Macintosh: Imaging With QuickDraw, "OpenPort"): a
rectangular region is 10 bytes, UnionRgn may make one bigger, and neither call writes outside the handle's own block. Drawing in the port is
limited to the two regions as the program left them ("The CGrafPort Record").
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
bad = []
if len(data) != 80:
    bad.append("the result record is %d bytes, not 80 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"PRG1" or stage != 3:
        bad.append("magic %r, stopped at stage %d of 3" % (magic, stage))
    for i, name in enumerate(("OpenPort", "OpenCPort")):
        row = data[8 + 32 * i:40 + 32 * i]
        vis_size, clip_size, grown = struct.unpack(">3i", row[:12])
        clip_box = struct.unpack(">4h", row[12:20])
        vis_box = struct.unpack(">4h", row[20:28])
        guard = struct.unpack(">I", row[28:32])[0]
        if (vis_size, clip_size) != (10, 10):
            bad.append("%s: visRgn and clipRgn are %d and %d bytes, not 10" % (name, vis_size, clip_size))
        if grown <= 10:
            bad.append("%s: clipRgn is %d bytes after UnionRgn made it two rectangles" % (name, grown))
        if clip_box != (0, 0, 30, 30):
            bad.append("%s: the box of clipRgn is %s, not (0, 0, 30, 30)" % (name, clip_box))
        if vis_box != (5, 6, 70, 80):
            bad.append("%s: the box of visRgn is %s, not (5, 6, 70, 80)" % (name, vis_box))
        if guard:
            bad.append("%s: %d bytes of the program's block changed" % (name, guard))
        drawn = tuple(b != 0 for b in data[72 + 4 * i:76 + 4 * i])
        if drawn[:2] != (True, False):
            bad.append("%s: painted inside and outside the visRgn the program set: %s, not (True, False)" % (name, drawn[:2]))
        if drawn[2:] != (True, False):
            bad.append("%s: painted inside and outside the clipRgn the program set: %s, not (True, False)" % (name, drawn[2:]))
for line in bad:
    print("  " + line)
print("%s: portrgn1" % ("FAIL" if bad else "PASS"))
sys.exit(1 if bad else 0)
