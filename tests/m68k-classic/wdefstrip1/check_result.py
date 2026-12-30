#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the menu strip fixture wdefstrip1: usage check_result.py RESULT.
A window whose definition function is the program's own (one of its 'WDEF' resources, or one it stored in windowDefProc, Inside Macintosh:
Macintosh Toolbox Essentials, "The Window Record") is not a document window of the system and does not carry the menu bar; a document
window does, and does again when its own definition is stored back. Each gap is the height of the frame above the content: the title bar,
and the menu strip when there is one. The window of the program's own 'WDEF' wears that definition's frame, which here is none. Prints PASS or FAIL lines."""
import struct
import sys

STRIP = 22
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
    if stage >= 2 and gap_b >= gap_a:
        bad.append("the window of the program's own WDEF has a frame of %d above its content, the document window %d: it carries the "
                   "menu bar too (or no window does)" % (gap_b, gap_a))
    # Darling keeps drawing the title bar of a window that got a definition in windowDefProc (it does not call through the field); what goes
    # is the menu strip, 22 points
    if stage >= 3 and gap_own != gap_a - STRIP:
        bad.append("with a definition of the program's own in windowDefProc the document window's frame above the content is %d, not %d"
                   % (gap_own, gap_a - STRIP))
    if stage >= 4 and gap_back != gap_a:
        bad.append("with its own definition stored back the window's frame above the content is %d, not %d" % (gap_back, gap_a))
    if stage >= 5 and gap_c != gap_a:
        bad.append("the document window made without storage has a frame of %d above its content, not %d" % (gap_c, gap_a))
    if stage >= 6 and gap_c_own != gap_a - STRIP:
        bad.append("with a definition of the program's own in its windowDefProc the window made without storage has a frame of %d above "
                   "its content, not %d" % (gap_c_own, gap_a - STRIP))
if bad:
    print("FAIL: wdefstrip1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wdefstrip1")
