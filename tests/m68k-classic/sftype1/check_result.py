#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Standard File type selection fixture (sftype1): usage check_result.py RESULT [EXIT_STATUS]. drive.py says what the
user types in each of the five dialogs; the reply names what that selected. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path = sys.argv[1]
rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
bad = []
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 180:
    print("FAIL: sftype1")
    print("  the result record is %d bytes, not 180 (the application did not reach its first dialog)" % len(d))
    sys.exit(1)
u16 = lambda at: struct.unpack(">H", d[at:at + 2])[0]
pstr = lambda at: d[at + 1:at + 1 + d[at]]
if d[:4] != b"SFK1":
    bad.append("bad magic %r" % d[:4])
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if u16(4) != 6:
    bad.append("the application stopped at dialog %d: it did not get past it" % u16(4))
for label, good, name, expected in (("z, a pause, h in the open dialog", 6, 8, b"hide.txt"),
                                    ("f in the open dialog", 40, 42, b"hide.txt"),
                                    ("Tab, h in the save dialog", 74, 76, b"hide.txt"),
                                    ("Tab, Tab, q in the save dialog", 108, 110, b"q"),
                                    ("h in the panel of StandardGetFile", 144, 146, b"hide.txt")):
    if u16(good) != 1:
        bad.append("%s: good is %d, not 1" % (label, u16(good)))
    elif pstr(name) != expected:
        bad.append("%s: fName is %r, not %r" % (label, pstr(name), expected))
if u16(142) != 1:
    bad.append("the dialog hook did not see the item of the character f (sfHookCharOffset + 'f')")
if bad:
    print("FAIL: sftype1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sftype1")
