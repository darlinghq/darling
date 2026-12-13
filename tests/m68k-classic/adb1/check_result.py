#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the adb1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, count, addr1, orig1, addr9, info, bad_info = struct.unpack(">4shhbxhhh", data[:16])
    if magic != b"ADB1":
        bad.append("bad magic %r" % magic)
    if count < 1:
        bad.append("CountADBs gave %d: the keyboard and mouse of the bus are missing" % count)
    if addr1 < 1 or orig1 != addr1:
        bad.append("GetIndADB(1) gave address %d with a block that says %d" % (addr1, orig1))
    if addr9 >= 0:
        bad.append("GetIndADB for an index with no device gave %d, not a negative value" % addr9)
    if info != 0 or bad_info >= 0:
        bad.append("GetADBInfo gave %d for a device and %d where there is none" % (info, bad_info))
if bad:
    print("FAIL: adb1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: adb1")
