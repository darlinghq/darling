#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the MenuList fixture (menulist1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL
lines and exits 0 or 1. The structure: Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu List"."""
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
if len(data) != 24 or data[:4] != b"MLS1":
    bad.append("no result record of 24 bytes (the application did not reach its end)")
else:
    got = struct.unpack(">10H", data[4:])
    want = (1, 12, 1, 1, 1, 6, 1, 6, 1, 1)
    names = ("MenuList is an empty list after InitMenus", "lastMenu with two menus", "the first record is File",
             "the second record is Edit", "menuLeft and lastRight increase", "lastHMenu with one submenu",
             "the submenu record holds the submenu", "lastMenu after DeleteMenu", "Edit is then first", "its title is Edit")
    for n, g, w in zip(names, got, want):
        if g != w:
            bad.append("%s: %d, not %d" % (n, g, w))
if bad:
    print("FAIL: menulist1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: menulist1")
