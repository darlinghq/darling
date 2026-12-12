#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the cstack1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, base, a5, sp, below = struct.unpack(">4sLLLL", data[:20])
    if magic != b"STK1":
        bad.append("bad magic %r" % magic)
    if base != a5 - below:
        bad.append("CurStackBase is 0x%08x, not the lowest address of the globals, A5 - 0x%x = 0x%08x" % (base, below, a5 - below))
    if sp > base:
        bad.append("the stack pointer 0x%08x is above CurStackBase 0x%08x: the stack does not lie below the globals" % (sp, base))
if bad:
    print("FAIL: cstack1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cstack1")
