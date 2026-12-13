#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the lmq1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, vbl_head, vbl_tail, evt_head, drv_head, vcb_head, fs_head = struct.unpack(">4sLLLLLL", data[:28])
    if magic != b"LMQ1":
        bad.append("bad magic %r" % magic)
    for name, value in (("VBLQueue qHead", vbl_head), ("VBLQueue qTail", vbl_tail), ("EventQueue qHead", evt_head), ("the long at address 0", vcb_head), ("the long at address 4", fs_head)):
        if value != 0:
            bad.append("%s is 0x%08x at the start, not 0" % (name, value))
if bad:
    print("FAIL: lmq1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: lmq1")
