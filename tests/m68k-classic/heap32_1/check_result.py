#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the heap32_1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, ptr, deref, rnd, err = struct.unpack(">4sLLHH", data[:16])
    if magic != b"HP32":
        bad.append("bad magic %r" % magic)
    if err != 0:
        bad.append("an allocation failed (%d)" % err)
    if ptr >= 0x80000000 or deref >= 0x80000000:
        bad.append("a block of a 32-bit application is at 0x%08x / 0x%08x, not below 2 GiB, where its code takes the top address bit for a flag" % (ptr, deref))
    if rnd != 1:
        bad.append("a store through the block's address with bit 31 cleared did not reach the block")
if bad:
    print("FAIL: heap32_1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: heap32_1")
