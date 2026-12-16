#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the menu choice fixture (cmenu1): usage check_result.py WORK. WORK has CMN1.m2, the record the application wrote
after MenuSelect returned (see code1.s): the number of mouse-downs in the menu bar and MenuSelect's result. The mouse clicked the title
File and then an item of the part of the menu that lies over the menu bar. Prints PASS or FAIL and exits 0 or 1."""
import os
import struct
import sys

RECORD = 28
work = sys.argv[1]
bad = []
try:
    data = open(os.path.join(work, "CMN1.m2"), "rb").read()
except OSError:
    data = b""
if len(data) < RECORD:
    bad.append("CMN1.m2 is %d bytes (the application did not get past MenuSelect)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    select, downs = struct.unpack(">Ih", data[20:26])
    menu, item = select >> 16, select & 0xFFFF
    if magic != b"CMN1" or stage != 3:
        bad.append("bad magic %r or stage %d (not CMN1, 3)" % (magic, stage))
    if downs != 1:
        bad.append("%d mouse-downs in the menu bar, not 1" % downs)
    if select == 0:
        bad.append("MenuSelect returned 0: the click on an item of the open menu chose nothing")
    elif menu != 128 or not 1 <= item <= 3:
        bad.append("MenuSelect returned menu %d item %d, not an item at the top of the menu 128" % (menu, item))
if bad:
    print("FAIL: cmenu1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: cmenu1")
