#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window focus fixture (stack2): usage check_result.py RESULT STACKING.
STACKING has the titles of the windows on the screen from the bottom to the top, one per line.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, stacking = sys.argv[1], sys.argv[2]
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not get to its end: no click came?)" % len(data))
else:
    magic, stage, pad, a, b, code, found, win, front = struct.unpack(">4sHHIIHHII", data)
    if magic != b"STK2":
        bad.append("bad magic %r" % magic)
    if not found:
        bad.append("no mouse-down event came for the click in the back window")
    else:
        if code != 3 or win != b:
            bad.append("FindWindow says %d for window 0x%x (3 for B, 0x%x expected)" % (code, win, b))
        if front != a:
            bad.append("FrontWindow is 0x%x after the click, not A (0x%x): the window system's focus changed the Window Manager's order "
                       "although the program selected nothing" % (front, a))
try:
    titles = [l.strip() for l in open(stacking).read().splitlines() if l.strip()]
except OSError:
    titles = []
ours = [t for t in titles if t in ("front", "back")]
if ours != ["back", "front"]:
    bad.append("the windows are stacked %s from the bottom to the top after the click, not back, front (the window system raised the "
               "window that was clicked)" % (", ".join(ours) or "(not available)"))
if bad:
    print("FAIL: stack2")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: stack2")
