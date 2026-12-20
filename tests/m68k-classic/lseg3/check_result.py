#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the segment-loading fixture (lseg3): usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or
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
    magic, window, loaded, total, returned = struct.unpack(">4sHHHH", data[:12])
    if magic != b"LSG3":
        bad.append("bad magic %r" % magic)
    if window != 1:
        bad.append("the program did not get the CODE resources")
    if loaded != 6:
        bad.append("%d of the 6 segments returned their number" % loaded)
    if total != 2 + 3 + 4 + 5 + 6 + 7:
        bad.append("the segments returned %d in all, not 27" % total)
    if returned != 1:
        bad.append("the application did not get past the segment calls")
if bad:
    print("FAIL: lseg3")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: lseg3")
