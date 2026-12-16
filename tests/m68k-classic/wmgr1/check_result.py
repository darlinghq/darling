#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the Window Manager port fixture (wmgr1): usage check_result.py WORK screen|windows.
WORK has WMGR.r1 (see code1.s). Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, case = sys.argv[1], sys.argv[2]
bad = []
try:
    data = open(os.path.join(work, "WMGR.r1"), "rb").read()
except OSError:
    data = b""
if len(data) < 28:
    print("FAIL: wmgr1 (%s)\n  WMGR.r1 is %d bytes (the application did not get that far)" % (case, len(data)))
    sys.exit(1)
(magic, stage, port, lowmem, rect, vis, b_in_b, b_desk, a_in_b, a_in_a, a_desk, drawnew_a,
 drawnew_done) = struct.unpack(">4s12H", data[:28])
if magic != b"WMP1" or stage != 7:
    bad.append("bad magic %r or stage %d, not 7 (2: GetWMgrPort, 3: ClipAbove(B), 4: ClipAbove(A), 5: DrawNew(A), "
               "6: DrawNew(B))" % (magic, stage))
if (port, lowmem, rect, vis) != (1, 1, 1, 1):
    bad.append("GetWMgrPort: port %d, named by WMgrPort %d, portRect the screen %d, visRgn the desktop %d (1 each expected)"
               % (port, lowmem, rect, vis))
if (b_in_b, b_desk) != (1, 1):
    bad.append("ClipAbove(B): a point of B %d and of the desktop %d in the clipRgn, not 1 and 1" % (b_in_b, b_desk))
if (a_in_b, a_in_a, a_desk) != (0, 1, 1):
    bad.append("ClipAbove(A): a point of B %d, of A %d and of the desktop %d in the clipRgn, not 0, 1 and 1" % (a_in_b, a_in_a, a_desk))
if drawnew_a < 1:
    bad.append("DrawNew(A, TRUE) after SizeWindow(A, FALSE): %d update events for A, not at least 1" % drawnew_a)
if drawnew_done != 1:
    bad.append("SaveOld(B), DrawNew(B, FALSE) did not come back")
if bad:
    print("FAIL: wmgr1 (%s)" % case)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wmgr1 (%s)" % case)
