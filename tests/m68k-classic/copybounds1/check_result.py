#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the caller-owned BitMap bounds fixture."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 40:
    bad.append("the result record is %d bytes, not 40" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"CBD1":
        bad.append("bad magic %r" % magic)
    if stage != 1:
        bad.append("the copy was not reached")
    if data[8:40] != b"\xff" * 32:
        bad.append("CopyBits did not copy all 16 by 16 pixels through the allocated rows")
if bad:
    print("FAIL: copybounds1")
    for item in bad:
        print("  " + item)
    sys.exit(1)
print("PASS: copybounds1")
