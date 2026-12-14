#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the swmmu1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, returned, old, old2 = struct.unpack(">4sHHH", data[:10])
    expect = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    if magic != b"SMM1":
        bad.append("bad magic %r" % magic)
    if returned != 1:
        bad.append("_SwapMMUMode did not return")
    elif old != expect:
        bad.append("the mode _SwapMMUMode gave back is %d, the application's own is %d" % (old, expect))
    elif old2 != expect:
        bad.append("a second call gave back %d, not %d: the call changed the mode of an application that cannot change it" % (old2, expect))
if bad:
    print("FAIL: swmmu1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: swmmu1")
