#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the mplock1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, bits = struct.unpack(">4sL", data[:8])
    if magic != b"MPL1":
        bad.append("bad magic %r" % magic)
    for n, writer in enumerate(("BSET", "stores in a loop", "_BlockMove", "BSET in a second block of master pointers")):
        if not bits >> (2 * n) & 1:
            bad.append("locked by %s, the block moved" % writer)
        if not bits >> (2 * n + 1) & 1:
            bad.append("unlocked again after %s, the block did not move" % writer)
if bad:
    print("FAIL: mplock1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: mplock1")
