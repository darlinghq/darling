#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the vblremove1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 16:
    bad.append("the result record is %d bytes, not 16 (the application did not reach its end)" % len(data))
else:
    magic, loops, zero, runs, again, err, queue = struct.unpack(">4sHHHHhH", data)
    if magic != b"VBR1":
        bad.append("bad magic %r" % magic)
    if err != 0:
        bad.append("a VInstall or a VRemove failed (%d)" % err)
    if loops < 100 or runs < 5:
        bad.append("the task was installed %d times and ran %d times: too few to say anything" % (loops, runs))
    if queue != 0:
        bad.append("VBLQueue in low memory did not hold the task's queue (bits %d: successor of the system's element, tail, more or less than that element after VRemove, qLink, A0 of the task)" % queue)
    if zero != 0:
        bad.append("%d of %d removed tasks had a vblCount of 0: counted down to 0, but never run" % (zero, loops))
    if again < 15:
        bad.append("installed again, the task ran %d times in about 30 ticks with a count of 1" % again)
if bad:
    print("FAIL: vblremove1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: vblremove1")
