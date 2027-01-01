#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fixture of segments in a second resource file (lseg5): usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or
FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "_LoadSeg" in line:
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
    magic, ref, loaded, total, returned = struct.unpack(">4shHHH", data[:12])
    if magic != b"LSG5":
        bad.append("bad magic %r" % magic)
    if ref <= 0:
        bad.append("_OpenResFile of the second file answered %d" % ref)
    if loaded != 2 or total != 2 + 3 or returned != 1:
        bad.append("%d of the 2 segments returned their number (sum %d)" % (loaded, total))
if bad:
    print("FAIL: lseg5")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: lseg5")
