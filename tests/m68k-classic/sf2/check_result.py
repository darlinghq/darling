#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Standard File dialog hook fixture (sf2): usage check_result.py RESULT [EXIT_STATUS]. Prints PASS or FAIL lines and
exits 0 or 1. The user pressed Open (Return) with nothing selected in an SFGetFile dialog whose hook had enabled the Open button and answers the
items it is given as they are. Standard File passes the item to the hook, as for any item ModalDialog returns, and acts on what the hook answers:
the Open item ends the dialog with sfGood TRUE and the folder shown, with no name (Inside Macintosh: Files, Standard File Package, "Writing a
Dialog Hook Function": the package handles the item the hook returns; "Selecting Volumes and Directories": a dialog for choosing the folder shown
has the hook enable the button, and the folder shown is the choice when nothing is selected)."""
import struct
import sys

path = sys.argv[1]
rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
bad = []
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 44:
    print("FAIL: sf2")
    print("  the result record is %d bytes, not 44 (the application did not reach its dialog)" % len(d))
    sys.exit(1)
u16 = lambda at: struct.unpack(">H", d[at:at + 2])[0]
s16 = lambda at: struct.unpack(">h", d[at:at + 2])[0]
pstr = lambda at: d[at + 1:at + 1 + d[at]]
if d[:4] != b"SFP2":
    bad.append("bad magic %r" % d[:4])
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if u16(4) != 2:
    bad.append("the application stopped at step %d: the dialog did not end after the user pressed Open" % u16(4))
if u16(6) & 0x7 != 0x7:
    bad.append("the dialog hook saw 0x%x, not 0x7 (the first call, -1, the Open item, 1, and the last call, -2)" % u16(6))
if u16(8) != 1:
    bad.append("SFGetFile: good is %d, not 1 (the user pressed Open with nothing selected and the hook answered item 1)" % u16(8))
if s16(10) == 0 or s16(10) == 0x7F7F:
    bad.append("SFGetFile: vRefNum is %d (the folder shown is the answer)" % s16(10))
if pstr(12) != b"":
    bad.append("SFGetFile: fName is %r, not empty (nothing was selected)" % pstr(12))
if bad:
    print("FAIL: sf2")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sf2")
