#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the pic32 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG BITS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log, bits = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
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
    magic, pic, pixel = struct.unpack(">4sLH", data[:10])
    if magic != b"PIC3":
        bad.append("bad magic %r" % magic)
    if pixel != 1:
        bad.append("the frame of the picture was not drawn (GetPixel gave %d, picture handle 0x%08X) with %s-bit addressing" % (pixel, pic, bits))
if bad:
    print("FAIL: pic32")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: pic32")
