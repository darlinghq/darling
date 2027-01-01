#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the QuickDraw routines fixture (qdmisc1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 24:
    bad.append("the result record is %d bytes, not 24 (the application did not reach its end)" % len(data))
else:
    magic, stage, pad = struct.unpack(">4sHH", data[:8])
    pix = data[8:12]
    top, left, bottom, right = struct.unpack(">4h", data[12:20])
    hexbytes = data[20:24]
    if magic != b"QDM1":
        bad.append("bad magic %r" % magic)
    # The fourth point, (-5, -5), is outside the port: GetPixel reads whatever the screen holds there (Inside Macintosh I-197: the pixel need
    # not belong to the port), here the desktop beside the window, so only the call's return is checked
    if pix[:3] != bytes([1, 0, 0]) or pix[3] > 1:
        bad.append("GetPixel gave %s at (15, 15) inside the painted rectangle, (30, 30), (9, 15) next to it and (-5, -5) outside the port; "
                   "expected 1, 0, 0 and 0 or 1" % list(pix))
    if (top, left, bottom, right) != (20, 10, 40, 30):
        bad.append("Pt2Rect of (h 10, v 40) and (h 30, v 20) is top %d left %d bottom %d right %d, not 20, 10, 40, 30" % (top, left, bottom, right))
    if hexbytes != bytes([0xFF, 0x00, 0xAA, 0x55]):
        bad.append("StuffHex of 'FF00 aa55' stored %s, not FF 00 AA 55" % hexbytes.hex())
    if stage != 5:
        bad.append("the last check reached is %d, not 5" % stage)
if bad:
    print("FAIL: qdmisc1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: qdmisc1")
