#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the stored window definition fixture wdefstore1: usage check_result.py RESULT.
The Window Manager calls the definition function whose handle windowDefProc holds (Inside Macintosh volume I, Window Manager, "Defining
Your Own Windows"): the one the program stored there calculates the regions, draws the frame and says which part a point is in. Prints
PASS or FAIL lines."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 24:
    bad.append("the result record is %d bytes, not 24 (the application did not reach its end)" % len(data))
else:
    magic, stage, gap_a, top_own, left_own, hit, draws, gap_back, top_c, disposes = struct.unpack(">4sH8h", data[:22])
    if magic != b"WDT1":
        bad.append("bad magic %r" % magic)
    if stage != 5:
        bad.append("the application stopped at stage %d of 5" % stage)
    if stage >= 2:
        if (top_own, left_own) != (5, 3):
            bad.append("with the program's definition in windowDefProc the frame is %d above and %d left of the content, not 5 and 3 "
                       "(the document window had %d above)" % (top_own, left_own, gap_a))
        if draws < 1:
            bad.append("the definition got no wDraw")
        if hit != 4:  # inDrag
            bad.append("FindWindow gives %d for a point the definition calls wInDrag, not inDrag (4)" % hit)
    if stage >= 3 and gap_back != gap_a:
        bad.append("with its own definition stored back the window's frame above the content is %d, not %d" % (gap_back, gap_a))
    if stage >= 4 and top_c != 5:
        bad.append("the window made without storage has a frame of %d above its content with the program's definition, not 5" % top_c)
    if stage >= 5 and disposes != 1:
        bad.append("DisposeWindow: the stored definition got wDispose %d times, not 1" % disposes)
if bad:
    print("FAIL: wdefstore1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wdefstore1")
