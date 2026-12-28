#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the menu bar fixture mbarhide1: usage check_result.py RESULT screen|windows.
With MBarHeight 0 the menu bar is hidden: a point in its place is the window's below it, and the menu's command key still works (MacTech,
"Menu Bar Hide & Seek", volume 7 issue 2). Prints PASS or FAIL."""
import struct
import sys

case = sys.argv[2]
name = "mbarhide1 (%s)" % case
bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    states = [struct.unpack(">HHHL", data[6 + 10 * i:16 + 10 * i]) for i in range(3)]
    if magic != b"MBH1" or stage != 3:
        bad.append("magic %r, stage %d of 3" % (magic, stage))
    for label, (height, part, ours, key) in zip(("shown", "hidden", "shown again"), states):
        want = 0 if label == "hidden" else 20
        if height != want:
            bad.append("%s: MBarHeight is %d, not %d" % (label, height, want))
        if key != 0x00800001:
            bad.append("%s: MenuKey gives 0x%08x, not menu 128 item 1" % (label, key))
        if label == "hidden" and (part != 3 or ours != 1):
            bad.append("%s: FindWindow gives %d (own window: %d), not inContent of the program's window" % (label, part, ours))
        # on the classic screen the bar is along the top of the screen; where it is among the windows of the window system is
        # the window system's business
        if label != "hidden" and case == "screen" and part != 1:
            bad.append("%s: FindWindow gives %d, not inMenuBar" % (label, part))
if bad:
    print("FAIL: " + name)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: " + name)
