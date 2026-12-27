#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the vblwait1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, e1, e2, runs, left, ticks, ratio = struct.unpack(">4shhH2xLLL", data[:24])
    if magic != b"VBW1":
        bad.append("bad magic %r" % magic)
    if e1 != 0 or e2 != 0:
        bad.append("VInstall gave %d and VRemove %d" % (e1, e2))
    # the task runs at every tick (Inside Macintosh volume II, Vertical Retrace Manager), also while the application runs without a trap and the
    # routine itself makes one: the wait ends after about 30 ticks
    if left == 0 or runs < 30:
        bad.append("the loop gave up with the routine run %d times (30 wanted) after %d ticks" % (runs, ticks))
    elif ticks > 120:
        bad.append("the routine took %d ticks to run 30 times" % ticks)
    if ratio != 0x8000:
        bad.append("FixRatio(1, 2) gave the routine 0x%08x, not 0x00008000" % ratio)
if bad:
    print("FAIL: vblwait1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: vblwait1")
