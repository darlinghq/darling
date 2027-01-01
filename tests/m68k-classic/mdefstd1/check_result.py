#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the standard menu definition fixture (mdefstd1): usage check_result.py RESULT EXIT_STATUS. Prints PASS
or FAIL lines and exits 0 or 1. The menu record and the parameters of a menu definition procedure: Inside Macintosh volume I, Menu
Manager, "Menus in Memory" and "Writing Your Own Menu Definition Procedure"; the draw and choose messages: Macintosh Toolbox Essentials, "The Menu Definition
Procedure"."""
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
if len(data) != 32 or data[:4] != b"MDF1":
    bad.append("no result record of 32 bytes (the application did not reach its end)")
else:
    got = struct.unpack(">14H", data[4:])
    want = (1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1)
    names = ("menuProc of a NewMenu menu is not NIL", "menuProc of a GetMenu menu is not NIL", "the two are the same handle",
             "it is the handle of 'MDEF' 0", "the procedure pops its parameters", "the GetMenu menu has its item",
             "a handle made after DisposeHandle of a menu keeps its bytes", "one CalcMenuSize calls a definition that passes on once", "the draw message draws the item",
             "the choose message gives the item at the point", "the choose message gives 0 outside the menu",
             "the choose message gives 0 for a disabled item", "a definition can dispose of another menu",
             "a definition gets the size from the standard one and changes it")
    for n, g, w in zip(names, got, want):
        if g != w:
            bad.append("%s: %d, not %d" % (n, g, w))
if bad:
    print("FAIL: mdefstd1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: mdefstd1")
