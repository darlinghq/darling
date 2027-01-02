#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the memfam1 fixture (the Toolbox Utilities): usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, maxblock, total, contig, stack, empty, size, zones, err = struct.unpack(">4sLLLLLLHh", data)
    if magic != b"MMF1":
        bad.append("bad magic %r" % magic)
    if maxblock == 0 or maxblock > 0x7FFFFFFF:
        bad.append("MaxBlock gave %d" % maxblock)
    # the contiguous size is in A0, which the trap dispatcher gives back to the caller only for a trap word with bit 8 set; _PurgeSpace has none
    if total < maxblock:
        bad.append("PurgeSpace gave total %d for MaxBlock %d" % (total, maxblock))
    if stack == 0 or stack > 0x7FFFFFFF:
        bad.append("StackSpace gave %d" % stack)
    if empty != 0:
        bad.append("the handle of NewEmptyHandle has the block address %#x, not NIL" % empty)
    if err != 0:
        bad.append("MemError after SetPtrSize was %d" % err)
    if size != 64:
        bad.append("GetPtrSize after SetPtrSize(64) gave %d" % size)
    if zones != 1:
        bad.append("HandleZone and PtrZone did not both give ApplicationZone")
if bad:
    print("FAIL: memfam1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: memfam1")
