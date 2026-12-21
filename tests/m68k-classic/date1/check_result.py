#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the date1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic = data[:4]
    date = struct.unpack(">7h", data[4:18])
    seconds, = struct.unpack(">L", data[18:22])
    if magic != b"DAT1":
        bad.append("bad magic %r" % magic)
    if date != (2000, 1, 1, 0, 0, 0, 7):
        bad.append("_SecondsToDate gave %r, not (2000, 1, 1, 0, 0, 0, 7) (year, month, day, hour, minute, second, dayOfWeek)" % (date,))
    if seconds != 3029529600:
        bad.append("_DateToSeconds gave %d, not 3029529600" % seconds)
if bad:
    print("FAIL: date1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: date1")
