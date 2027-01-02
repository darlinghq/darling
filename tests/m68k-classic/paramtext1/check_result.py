#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the ParamText fixture paramtext1: usage check_result.py RESULT. Prints PASS or FAIL lines."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 44:
    bad.append("the result record is %d bytes, not 44 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"PTX1" or stage != 3:
        bad.append("the application stopped at stage %d of 3" % stage)
    for i, want in enumerate((b"12.50", b"", b"Ann", b"")):
        field = data[6 + 8 * i:14 + 8 * i]
        expect = bytes([len(want)]) + want
        if field != expect.ljust(8, b"\0"):
            bad.append("DAStrings[%d] is %r, not %r" % (i, field, expect))
        if data[38 + i] != len(expect):
            bad.append("the handle of DAStrings[%d] has %d bytes, not %d" % (i, data[38 + i], len(expect)))
if bad:
    print("FAIL: paramtext1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: paramtext1")
