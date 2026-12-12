#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the qderr1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, newgw, rng, ok = struct.unpack(">4sHhh", data[:10])
    if magic != b"QDE1":
        bad.append("bad magic %r" % magic)
    if newgw != 0:
        bad.append("NewGWorld gave %d" % newgw)
    else:
        if rng != -153:
            bad.append("QDError after a SetEntries range past the table is %d, not cRangeErr (-153)" % rng)
        if ok != 0:
            bad.append("QDError after a valid SetEntries is %d, not 0" % ok)
if bad:
    print("FAIL: qderr1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: qderr1")
