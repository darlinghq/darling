#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the strip1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG BITS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log, bits = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
want = 0xE4B2C208 if bits == "32" else 0x00B2C208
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
    magic, result = struct.unpack(">4sL", data[:8])
    if magic != b"STR1":
        bad.append("bad magic %r" % magic)
    if result != want:
        bad.append("_StripAddress of 0xE4B2C208 gave 0x%08X with %s-bit addressing, not 0x%08X" % (result, bits, want))
if bad:
    print("FAIL: strip1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: strip1")
