#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the snddisp4 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, result, moved = struct.unpack(">4sLl", data)
    if magic != b"SDQ1":
        bad.append("bad magic %r" % magic)
    if result != 0:
        bad.append("the LONGINT result is 0x%08x, not 0" % result)
    if moved != 0:
        bad.append("the stack pointer moved by %d bytes past the result: the call takes no parameters" % moved)
if bad:
    print("FAIL: snddisp4")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: snddisp4")
