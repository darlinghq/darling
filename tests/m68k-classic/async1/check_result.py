#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the async1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, calls, d0, a0, pbaddr, ioresult, trap, nocomp = struct.unpack(">4sHHLLHHH", data[:22])
    if magic != b"AS11":
        bad.append("bad magic %r" % magic)
    if calls != 1:
        bad.append("the completion routine ran %d times, not once" % calls)
    else:
        if d0 != 0:
            bad.append("the completion routine saw D0 = %d, not the result noErr" % d0)
        if a0 != pbaddr:
            bad.append("the completion routine saw A0 = 0x%08x, not the parameter block 0x%08x" % (a0, pbaddr))
    if ioresult != 0 or nocomp != 0:
        bad.append("ioResult after the asynchronous calls is %d and %d, not noErr: the calls are complete when the trap returns" % (ioresult, nocomp))
    if trap != 0:
        bad.append("the trap returned %d in D0" % trap)
if bad:
    print("FAIL: async1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: async1")
