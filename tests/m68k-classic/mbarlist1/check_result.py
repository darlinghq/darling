#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the menu bar list fixture (mbarlist1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL
lines and exits 0 or 1. The menu list: Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu List", GetNewMBar,
GetMenuBar and SetMenuBar."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 24 or data[:4] != b"MBL1":
    bad.append("no result record of 24 bytes (the application did not reach its end)")
else:
    got = struct.unpack(">10H", data[4:])
    want = (12, 128, 129, 1, 1, 1, 1, 0, 1, 0)
    names = ("lastMenu of GetNewMBar's list of two menus", "the first record's MenuHandle is menu 128",
             "the second record's MenuHandle is menu 129", "GetNewMBar does not change the current menu list",
             "SetMenuBar makes it the current menu list, with the same MenuHandles", "AddResMenu on the first record's menu returns",
             "GetMenuBar returns a copy of the current list", "ClearMenuBar empties the current list",
             "SetMenuBar of the copy restores both menus", "reserved")
    for n, g, w in zip(names, got, want):
        if g != w:
            bad.append("%s: %d, not %d" % (n, g, w))
if bad:
    print("FAIL: mbarlist1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: mbarlist1")
