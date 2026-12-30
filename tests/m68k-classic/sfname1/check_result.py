#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the sfname1 fixture: usage check_result.py RESULT [EXIT_STATUS]. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if len(data) != 12:
    bad.append("the result record is %d bytes, not 12 (the application did not reach its end)" % len(data))
else:
    magic, _, _, inside, outside = struct.unpack(">4sHHHH", data)
    if magic != b"SFN1":
        bad.append("bad magic %r" % magic)
    if inside == 0:
        bad.append("no ink inside the box: the folder name was not drawn")
    if outside != 0:
        bad.append("%d black pixels to the right of the box: the folder name runs past it" % outside)
if bad:
    print("FAIL: sfname1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sfname1")
