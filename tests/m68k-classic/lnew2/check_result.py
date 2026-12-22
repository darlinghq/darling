#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the lnew2 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1. The list record's first
field is rView (Inside Macintosh: Macintosh Toolbox Essentials, List Manager, "ListRec"), the rectangle the program gave."""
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
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, handle, msg, calls, listarg, rect, closed = struct.unpack(">4sLHHL8sH", data[:26])
    if magic != b"LST2":
        bad.append("bad magic %r" % magic)
    if handle == 0:
        bad.append("LNew with theProc 128 gave NIL (the LDEF resource is not used)")
    elif listarg != handle:
        bad.append("the definition got the list 0x%08x, not the ListHandle 0x%08x that LNew gave" % (listarg, handle))
    if calls != 1 or msg != 0:
        bad.append("the definition ran %d times with first message %d when LNew returned, not once with lInitMsg (0)" % (calls, msg))
    if struct.unpack(">4h", rect) != (10, 10, 26, 110):
        bad.append("the cell rectangle the definition got is %r, not (10, 10, 26, 110)" % (struct.unpack(">4h", rect),))
    last = struct.unpack(">L", data[28:32])[0]
    if last != 0x00010000:
        bad.append("LLastClick after a click on the second row gave 0x%08x, not the cell v 1, h 0" % last)
    if closed != 1:
        bad.append("the definition did not get lCloseMsg when the list was disposed of")
if bad:
    print("FAIL: lnew2")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: lnew2")
