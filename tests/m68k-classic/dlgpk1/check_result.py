#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the dlgpk1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1. The program keeps its 'DLOG',
'DITL' and 'CNTL' (and 'PICT' and 'ICON') resources of ID 300 packed and has the routine in the Resource Manager's check-load vector unpack them, so that
GetNewDialog (Macintosh Toolbox Essentials, "Creating a Dialog Box From a Resource") finds the dialog the program describes, with its picture item, and so does
the Standard File Package when CustomGetFile is given the dialog ID."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 16:
    bad.append("the result record is %d bytes, not 16 (the application did not reach its end)" % len(data))
else:
    magic, dialog, type9, hooks, ctype9, good = struct.unpack(">4sLHHHH", data)
    if magic != b"DLP1":
        bad.append("bad magic %r" % magic)
    if dialog == 0:
        bad.append("GetNewDialog gave NIL for the packed 'DLOG' 300")
    if type9 != 64:
        bad.append("item 9 of the dialog of GetNewDialog has type %d, not 64 (picItem)" % type9)
    if hooks < 3:
        bad.append("the routine in the check-load vector unpacked %d resources, not at least 3 ('DLOG', 'DITL' and 'CNTL')" % hooks)
    if ctype9 != 64:
        bad.append("item 9 of the dialog of CustomGetFile has type %d, not 64 (the program's dialog, not the built-in one)" % ctype9)
    if good != 0:
        bad.append("sfGood is %d after the user cancelled" % good)
if bad:
    print("FAIL: dlgpk1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: dlgpk1")
