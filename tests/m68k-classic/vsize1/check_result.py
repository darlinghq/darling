#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the volume size fixture (vsize1): usage check_result.py RESULT EXIT_STATUS."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if rc != 0 or len(d) != 14 or d[:4] != b"VSZ1":
    print("FAIL: vsize1: exit status %d, result %r" % (rc, d))
    sys.exit(1)
error, blocks, size, free = struct.unpack(">hHIH", d[4:14])
if error != 0 or blocks != 0xFFFF or size != 0x8000 or free > blocks:
    print("FAIL: vsize1: error %d, %d blocks of %d bytes, %d free (0, 65535 blocks of 32768 expected)" % (error, blocks, size, free))
    sys.exit(1)
print("PASS: vsize1")
