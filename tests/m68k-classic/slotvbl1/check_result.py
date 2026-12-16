#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the slotvbl1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, e1, runs, a0, task, e2, runs2, e3 = struct.unpack(">4sHHLLHHh", data[:22])
    if magic != b"SVB1":
        bad.append("bad magic %r" % magic)
    if e1 != 0:
        bad.append("SlotVInstall gave %d" % e1)
    if not 5 <= runs <= 25:
        bad.append("the task ran %d times in about 30 ticks with a count of 2 (about 15 expected)" % runs)
    if a0 != task:
        bad.append("the task saw A0 = 0x%08x, not its own address 0x%08x" % (a0, task))
    if e2 != 0 or runs2 != 0:
        bad.append("after SlotVRemove: result %d and the task ran %d more times" % (e2, runs2))
    if e3 != -1:
        bad.append("SlotVRemove of a task that is not in the queue gave %d, not qErr (-1)" % e3)
if bad:
    print("FAIL: slotvbl1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: slotvbl1")
