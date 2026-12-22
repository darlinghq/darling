#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the caller-owned BitMap bounds fixture: a copy rectangle larger than the bounds is clipped to them."""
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
    # The bounds of the BitMaps are 8 by 8 and the copy rectangle is 16 by 16: only the 8 by 8 inside the bounds is copied. The rows
    # and columns beyond the bounds (storage that the BitMaps do not describe) stay as they were.
    if data[8:40] != b"\xff\x00" * 8 + b"\x00\x00" * 8:
        bad.append("CopyBits did not clip the 16 by 16 rectangle to the 8 by 8 bounds of the BitMaps")
if bad:
    print("FAIL: copybounds1")
    for item in bad:
        print("  " + item)
    sys.exit(1)
print("PASS: copybounds1")
