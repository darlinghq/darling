#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fixconv1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic = data[:4]
    if magic != b"FXC1":
        bad.append("bad magic %r" % magic)
    if data[4:14] != bytes.fromhex("3fffc000000000000000"):
        bad.append("Fix2X(1.5) gave %s, not 3fffc000000000000000" % data[4:14].hex())
    if data[14:24] != bytes.fromhex("bfff8000000000000000"):
        bad.append("Fix2X(-1) gave %s, not bfff8000000000000000" % data[14:24].hex())
    fix_back, frac_back, stack = struct.unpack(">LLL", data[24:36])
    if stack != 4:
        bad.append("Fix2X left the stack %d bytes lower than before the call, not 4 (it pops the number and leaves the result address)" % stack)
    if fix_back != 0x00018000:
        bad.append("X2Fix of 1.5 gave %08x, not 00018000" % fix_back)
    if frac_back != 0x20000000:
        bad.append("X2Frac of Frac2X(0.5) gave %08x, not 20000000" % frac_back)
if bad:
    print("FAIL: fixconv1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: fixconv1")
