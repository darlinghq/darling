#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the a5base1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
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
    magic, span = struct.unpack(">4sL", data[:8])
    if magic != b"A5B1":
        bad.append("bad magic %r" % magic)
    if span != 338:
        bad.append("A5 minus CurStackBase is %d, not the 338 bytes of globals below A5 (a program that walks its globals from CurStackBase to A5 would run past A5)" % span)
if bad:
    print("FAIL: a5base1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: a5base1")
