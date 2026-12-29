#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the widthcache1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

Inside Macintosh: Text, "The Global Width Table": after each FMSwapFont the low-memory global WidthPtr points to the table of the font of that
request (fSize at offset 1038), whose widths are those CharWidth gives. A program that measures text in two fonts by turns makes many such calls;
on a classic Mac they cost little, so 120 of them must take well under a second (60 ticks)."""
import struct
import sys

MAX_TICKS = 60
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
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, ticks, wrong, calls, tabg, tabc, cwg, cwc = struct.unpack(">4sIIIIIhh", data)
    if magic != b"WTC1":
        bad.append("bad magic %r" % magic)
    if calls != 124:
        bad.append("%d FMSwapFont calls were counted, not 124" % calls)
    if wrong:
        bad.append("after %d of the calls the global width table was not of the size asked for" % wrong)
    if cwg <= 0 or cwc <= 0:
        bad.append("CharWidth('W') = %d (Geneva 9), %d (Chicago 12)" % (cwg, cwc))
    if tabg != cwg << 16 or tabc != cwc << 16:
        bad.append("the tables' widths of 'W' 0x%08X, 0x%08X are not CharWidth's %d, %d" % (tabg, tabc, cwg, cwc))
    if ticks >= MAX_TICKS:
        bad.append("the 120 calls took %d ticks (%.1f s), not under %d" % (ticks, ticks / 60.0, MAX_TICKS))
    else:
        print("  the 120 calls took %d ticks" % ticks)
if bad:
    print("FAIL: widthcache1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: widthcache1")
