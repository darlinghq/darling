#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the window-less menu bar fixture (menubar1): usage check_result.py WORK.
WORK has MBAR1.out (see code1.s): the program has no window, the mouse went down on the title File and was moved down to the item Close.
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work = sys.argv[1]
RECORD = 18
try:
    data = open(os.path.join(work, "MBAR1.out"), "rb").read()
except OSError:
    data = b""
if len(data) < RECORD:
    print("FAIL: menubar1\n  MBAR1.out is %d bytes (the application did not get that far)" % len(data))
    sys.exit(1)
magic, stage, find, select, downs, v, h = struct.unpack(">4sHhIhhh", data[:RECORD])
bad = []
if magic != b"MBR1":
    bad.append("bad magic %r" % magic)
if downs < 1:
    bad.append("the program got no mouse-down in WaitNextEvent (stage %d)" % stage)
else:
    if find != 1:
        bad.append("FindWindow at (%d, %d), the first mouse-down, gives part %d, not inMenuBar" % (v, h, find))
    if select != (128 << 16 | 2):
        bad.append("MenuSelect gave 0x%08X, not menu 128 item 2 (Close)" % select)
if bad:
    print("FAIL: menubar1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: menubar1 (the mouse-down at (%d, %d) is in the menu bar and MenuSelect chose Close)" % (v, h))
