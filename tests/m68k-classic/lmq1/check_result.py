#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the lmq1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line:
                bad.append(line.strip())
    except OSError:
        pass
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 64:
    bad.append("the result record is %d bytes, not 64 (the application did not reach its end)" % len(data))
else:
    magic, vbl_head, vbl_tail, evt_head, drv_head, spare, vec1, first, walk, long_back, byte_back, vectors, heads, own = \
        struct.unpack(">4s13L", data[:56])
    if magic != b"LMQ1":
        bad.append("bad magic %r" % magic)
    for name, value in (("VBLQueue qHead", vbl_head), ("VBLQueue qTail", vbl_tail), ("EventQueue qHead", evt_head),
                        ("the long at address 4", vec1), ("the first long of the spare block", first),
                        ("the change of the vectors", vectors), ("the queue heads after the writes", heads)):
        if value != 0:
            bad.append("%s is 0x%08x, not 0" % (name, value))
    limit = 0x01000000 if int(os.environ.get("SIZE_FLAGS", "4000"), 16) & 0x80 == 0 else 0x100000000
    if spare == 0 or spare & 1 or spare + 0x10000 > limit:
        bad.append("the long at address 0 is 0x%08x: not an even address of 64 KiB below 0x%x" % (spare, limit))
    for name, value, want in (("the links followed from the empty queue head", walk, 2), ("the long read back through NIL", long_back, 0x12345678),
                              ("the byte read back through NIL", byte_back, 0x5A), ("the program's own long at address 0", own, 0x50FFC001)):
        if value != want:
            bad.append("%s is 0x%08x, not 0x%08x" % (name, value, want))
if bad:
    print("FAIL: lmq1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: lmq1")
