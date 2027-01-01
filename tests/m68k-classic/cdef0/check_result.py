#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the cdef0 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, handle, calls, done, mask, nocdef, inside, outside = struct.unpack(">4sLHHHHHH", data)
    if magic != b"CD00":
        bad.append("bad magic %r" % magic)
    if handle == 0:
        bad.append("NewControl with the wrapper definition gave NIL")
    if mask & 0b11 != 0b11:
        bad.append("the wrapper got the messages 0x%x, not at least drawCntl (0) and testCntl (1)" % mask)
    if nocdef != 0:
        bad.append("GetResource('CDEF', 0) found no resource %d times: the System has no standard button definition" % nocdef)
    if calls == 0 or done != calls:
        bad.append("the standard definition returned to the wrapper %d times for %d calls" % (done, calls))
    if inside != 10 or outside != 0:
        bad.append("TestControl gave %d inside and %d outside the button, not 10 and 0" % (inside, outside))
if bad:
    print("FAIL: cdef0")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cdef0")
