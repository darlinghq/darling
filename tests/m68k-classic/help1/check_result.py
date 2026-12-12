#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the help1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, on0, setr, on1, is_balloon, remove = struct.unpack(">4sHHHHH", data[:14])
    if magic != b"HLP1":
        bad.append("bad magic %r" % magic)
    if on0 >> 8 != 0:
        bad.append("balloon help was on at the start")
    if setr != 0 or remove != 0:
        bad.append("HMSetBalloons gave %d and HMRemoveBalloon %d, not noErr" % (setr, remove))
    if on1 >> 8 != 1:
        bad.append("HMGetBalloons after HMSetBalloons(TRUE) is 0x%04x, not TRUE" % on1)
    if is_balloon >> 8 != 0:
        bad.append("HMIsBalloon is TRUE: Darling shows no balloon")
if bad:
    print("FAIL: help1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: help1")
