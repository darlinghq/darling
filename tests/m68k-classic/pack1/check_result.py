#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the pack1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 12:
    bad.append("the result record is %d bytes, not 12 (the application did not reach its end)" % len(data))
else:
    magic, first, second, stack = struct.unpack(">4sHHl", data)
    if magic != b"PAK1":
        bad.append("bad magic %r" % magic)
    if (first, second) != (42, 54):
        bad.append("the package of the application's 'PACK' 1 answered %d and %d, not 42 and 54" % (first, second))
    if stack != 0:
        bad.append("the calls left the stack %d bytes off" % stack)
if bad:
    print("FAIL: pack1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: pack1")
