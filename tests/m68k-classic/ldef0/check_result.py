#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the ldef0 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1. The list record's first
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
if len(data) != 20:
    bad.append("the result record is %d bytes, not 20 (the application did not reach its end)" % len(data))
else:
    magic, handle, calls, done, mask, noldef = struct.unpack(">4sLHHHH", data[:16])
    if magic != b"LD00":
        bad.append("bad magic %r" % magic)
    if handle == 0:
        bad.append("LNew with the wrapper list definition gave NIL")
    if mask & 0b1011 != 0b1011:
        bad.append("the wrapper got the messages 0x%x, not at least lInitMsg (0), lDrawMsg (1) and lCloseMsg (3)" % mask)
    if noldef != 0:
        bad.append("GetResource('LDEF', 0) found no resource %d times: the System has no standard list definition" % noldef)
    if calls == 0 or done != calls:
        bad.append("the standard definition returned to the wrapper %d times for %d calls" % (done, calls))
if bad:
    print("FAIL: ldef0")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: ldef0")
