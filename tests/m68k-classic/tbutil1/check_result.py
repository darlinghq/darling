#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the tbutil1 fixture (the Toolbox Utilities): usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, delta, slope, angle, lmhi, lmlo, mhi, mlo = struct.unpack(">4sLlh2xLLLL", data)
    if magic != b"TBU1":
        bad.append("bad magic %r" % magic)
    if delta != 0x00070010:
        bad.append("_DeltaPoint gave 0x%08x, not 0x00070010 (vertical 7 in the high word, horizontal 16 in the low word)" % delta)
    if slope != -65536:
        bad.append("_SlopeFromAngle(45) gave %d, not -65536" % slope)
    if angle != 45:
        bad.append("_AngleFromSlope(-1.0) gave %d, not 45" % angle)
    if (lmhi, lmlo) != (0xFFFFFFFD, 0xABF41C00):
        bad.append("_LongMul(100000, -100000) gave 0x%08x%08x, not 0xfffffffdabf41c00" % (lmhi, lmlo))
    if (mhi << 32 | mlo) == 0:
        bad.append("_Microseconds gave 0")
if bad:
    print("FAIL: tbutil1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: tbutil1")
