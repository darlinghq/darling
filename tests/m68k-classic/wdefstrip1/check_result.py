#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window frame fixture wdefstrip1: usage check_result.py RESULT.
The height of the frame above the content, which a program reads from the window's structure region, is the title bar of the
system's frame and nothing else, as on a Mac: the menu bar that Darling shows inside a document window is not part of it (22 points for a
document window, observed on Mac OS X 10.14.4 with GetWindowBounds). A definition stored in windowDefProc that Darling does not call through
keeps that frame, and a window made with a definition of the program's own wears that one's frame, which here is none. Prints PASS or FAIL lines."""
import struct
import sys

TITLE_BAR = 22
bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 20:
    bad.append("the result record is %d bytes, not 20 (the application did not reach its end)" % len(data))
else:
    magic, stage, gap_a, gap_b, gap_own, gap_back, gap_c, gap_c_own = struct.unpack(">4sH6h", data[:18])
    if magic != b"WDS1":
        bad.append("bad magic %r" % magic)
    if stage != 6:
        bad.append("the application stopped at stage %d of 6" % stage)
    if stage >= 1 and gap_a != TITLE_BAR:
        bad.append("the document window's frame above the content is %d, not the title bar's %d" % (gap_a, TITLE_BAR))
    if stage >= 2 and gap_b >= gap_a:
        bad.append("the window of the program's own WDEF has a frame of %d above its content, the document window %d" % (gap_b, gap_a))
    for at, gap, which in ((3, gap_own, "with a definition of the program's own in windowDefProc the document window"),
                           (4, gap_back, "with its own definition stored back the window"),
                           (5, gap_c, "the document window made without storage"),
                           (6, gap_c_own, "with a definition of the program's own in its windowDefProc the window made without storage")):
        if stage >= at and gap != TITLE_BAR:
            bad.append("%s has a frame of %d above its content, not %d" % (which, gap, TITLE_BAR))
if bad:
    print("FAIL: wdefstrip1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wdefstrip1")
