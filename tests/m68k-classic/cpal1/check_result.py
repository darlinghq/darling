#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the cpal1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, red, green, blue, usage, tol, red3, clamp, untouched, done = struct.unpack(">4sHHHHHHHHH", data[:22])
    if magic != b"CPL1":
        bad.append("bad magic %r" % magic)
    if done != 1:
        bad.append("the application did not get through its calls")
    if (red, green, blue) != (0x1234, 0x5678, 0x9ABC):
        bad.append("the colour copied to entry 2 is %04x %04x %04x" % (red, green, blue))
    if (usage, tol) != (4, 0xFF):
        bad.append("the usage and tolerance copied are %d, %d, not 4, 255" % (usage, tol))
    if red3 != 0x1111:
        bad.append("the second entry copied is %04x, not 1111" % red3)
    if clamp != 0x2222:
        bad.append("a copy longer than the destination has room for gave %04x in entry 3, not 2222" % clamp)
    if untouched != 0:
        bad.append("an entry before the destination start was written (%04x)" % untouched)
if bad:
    print("FAIL: cpal1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cpal1")
