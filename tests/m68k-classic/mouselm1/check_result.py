#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the record of the fixture mouselm1: usage check_result.py RESULT. The mouse must not move during the run. Prints PASS or FAIL lines and exits
0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 56 or data[:4] != b"MLM1":
    bad.append("no result record (%d bytes): the application did not reach its end" % len(data))
else:
    v = struct.unpack(">24h2B2x", data[4:])
    rows = [[v[r * 8 + i * 2:r * 8 + i * 2 + 2] for i in range(4)] for r in range(3)]
    names = ("MTemp", "RawMouse", "Mouse", "GetMouse")
    for row, want, when in zip(rows, (rows[0][3], (100, 120), (200, 300)), ("after the event loop", "after the first move", "after the second move")):
        for name, got in zip(names, row):
            if got != want:
                bad.append("%s is %r %s, not %r" % (name, got, when, want))
    if v[24] == 0:
        bad.append("CrsrCouple is 0 at the start")
    if v[25] != 0:
        bad.append("CrsrNew is still set at the end")
print("FAIL: mouselm1" if bad else "PASS: mouselm1")
for b in bad:
    print("  " + b)
sys.exit(1 if bad else 0)
