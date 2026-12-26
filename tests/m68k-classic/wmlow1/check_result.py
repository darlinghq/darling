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
if len(data) < 42:
    print("FAIL: wmlow1 (%s)\n  WMLOW.r1 is %d bytes (the application did not get that far)" % (case, len(data)))
    sys.exit(1)
(magic, stage, open_a, covered_a, behind_open, behind_covered, one_a, one_b, behind_a, behind_b, desk,
 check_b, check_a, check_none, cycle_event, cycle_in, cycle_out, cycle_empty, cycle_restore,
 cycle_preserve) = struct.unpack(">4s19H", data[:42])
if magic != b"WML1" or stage != 9:
    bad.append("bad magic %r or stage %d, not 9 (2: CalcVis, 3: CalcVisBehind, 4: PaintOne, 5: PaintBehind, 6: PaintOne(NIL), 7: CheckUpdate, 8: update cycle)" % (magic, stage))
# the windows share the screen: B covers part of A, on the classic screen and with windows of the window system too, where the portBits of
# a window of the launcher is the screen memory (Inside Macintosh volume I, Window Manager, CalcVis: the content less the windows in front)
covered = 0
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
if (check_b, check_a, check_none) != (1, 1, 1):
    bad.append("CheckUpdate front-to-back results are B %d, A %d, none %d, not 1 each" % (check_b, check_a, check_none))
if cycle_event != 1:
    bad.append("CheckUpdate did not return the update event for A")
if (cycle_in, cycle_out, cycle_empty) != (1, 1, 1):
    bad.append("BeginUpdate: point in the update %d, point outside clipped %d, old update region empty %d (1 each expected)"
               % (cycle_in, cycle_out, cycle_empty))
if (cycle_restore, cycle_preserve) != (1, 1):
    bad.append("EndUpdate: visible region restored %d, invalidation during update preserved %d (1 each expected)"
               % (cycle_restore, cycle_preserve))
if bad:
    print("FAIL: wmlow1 (%s)" % case)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wmlow1 (%s)" % case)
