#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the gmach1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, err, value = struct.unpack(">4shL", data[:10])
    if magic != b"GMC1":
        bad.append("bad magic %r" % magic)
    if err != 0:
        bad.append("Gestalt(gestaltMachineType) gave %d, not noErr" % err)
    elif value not in (4, 6, 11, 22):
        bad.append("the machine type is %d, not a Macintosh that the 68k models stand for" % value)
if bad:
    print("FAIL: gmach1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: gmach1")
