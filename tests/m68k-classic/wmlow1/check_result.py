#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the Window Manager low-level routines fixture (wmlow1): usage check_result.py WORK screen|windows.
WORK has WMLOW.r1 (see code1.s). Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, case = sys.argv[1], sys.argv[2]
bad = []
try:
    data = open(os.path.join(work, "WMLOW.r1"), "rb").read()
except OSError:
    data = b""
if len(data) < 24:
    print("FAIL: wmlow1 (%s)\n  WMLOW.r1 is %d bytes (the application did not get that far)" % (case, len(data)))
    sys.exit(1)
magic, stage, open_a, covered_a, behind_open, behind_covered, one_a, one_b, behind_a, behind_b, desk = struct.unpack(">4s10H", data[:24])
if magic != b"WML1" or stage != 7:
    bad.append("bad magic %r or stage %d, not 7 (2: CalcVis, 3: CalcVisBehind, 4: PaintOne, 5: PaintBehind, 6: PaintOne(NIL))" % (magic, stage))
# on the classic screen the windows share the screen: B covers part of A; the window system composites its windows
covered = 0 if case == "screen" else 1
if (open_a, covered_a) != (1, covered):
    bad.append("CalcVis(A): the visible region has the open point %d and the point under B %d, not 1 and %d" % (open_a, covered_a, covered))
if (behind_open, behind_covered) != (1, covered):
    bad.append("CalcVisBehind(A): the visible region has the open point %d and the point under B %d, not 1 and %d"
               % (behind_open, behind_covered, covered))
# (a window of the window system can get an update event of its own at any time: a tiling compositor resizes it)
if one_a < 1 or (case == "screen" and one_b != 0):
    bad.append("PaintOne(A): %d update events for A and %d for B, not at least 1 and %s" % (one_a, one_b, "0" if case == "screen" else "any"))
if behind_a < 1 or behind_b < 1:
    bad.append("PaintBehind(B): %d update events for A and %d for B, not at least 1 each" % (behind_a, behind_b))
if desk != 1:
    bad.append("PaintOne(NIL) did not come back")
if bad:
    print("FAIL: wmlow1 (%s)" % case)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wmlow1 (%s)" % case)
