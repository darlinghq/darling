#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the sndbuf1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, e1, runs = struct.unpack(">4sHH", data[:8])
    if magic != b"SNB1":
        bad.append("bad magic %r" % magic)
    if e1 != 0:
        bad.append("VInstall gave %d" % e1)
    if not 45 <= runs <= 75:
        bad.append("the task ran %d times in 60 ticks with a count of 1" % runs)
if bad:
    print("FAIL: sndbuf1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sndbuf1")
