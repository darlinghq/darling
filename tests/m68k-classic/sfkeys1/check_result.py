#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Standard File keyboard fixture (sfkeys1): usage check_result.py RESULT [EXIT_STATUS]. In each of the two SFGetFile dialogs
the user pressed Down, Up and then Return: the dialog comes up with the first file of the list selected, alpha.txt (the folder zdir sorts after it), and it is
selected again and opened, so the reply is good
with that name and its Finder type 'TEXT'. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path = sys.argv[1]
rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
bad = []
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 80:
    print("FAIL: sfkeys1")
    print("  the result record is %d bytes, not 80 (the application did not reach its first dialog)" % len(d))
    sys.exit(1)
u16 = lambda at: struct.unpack(">H", d[at:at + 2])[0]
pstr = lambda at: d[at + 1:at + 1 + d[at]]
if d[:4] != b"SFK1":
    bad.append("bad magic %r" % d[:4])
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if u16(4) != 3:
    bad.append("the application stopped at dialog %d: it did not get past it" % u16(4))
for label, good, name in (("SFGetFile with a dialog hook", 6, 8), ("SFGetFile without a hook", 42, 44)):
    if u16(good) != 1:
        bad.append("%s: good is %d after Down, Up and Return, not 1 (the first file chosen)" % (label, u16(good)))
    if pstr(name) != b"alpha.txt":
        bad.append("%s: fName is %r after Down, Up and Return, not 'alpha.txt' (the first file of the list)" % (label, pstr(name)))
if d[76:80] != b"TEXT":
    bad.append("SFGetFile with a dialog hook: fType is %r, not 'TEXT'" % d[76:80])
if u16(40) & 3 != 3:
    bad.append("the dialog hook saw 0x%x, not the first call (-1) and the last call (-2)" % u16(40))
if bad:
    print("FAIL: sfkeys1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sfkeys1")
