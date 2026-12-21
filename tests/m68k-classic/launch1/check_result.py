#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the files of the launch1 fixture: usage check_result.py WORKDIR EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (a launch that succeeds ends the program as ExitToShell does: status 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line:
                bad.append(line.strip())
    except OSError:
        pass
try:
    data = open(os.path.join(work, "LAUNCH1.result"), "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach it)" % len(data))
else:
    magic, err1, psn, missing, vol = struct.unpack(">4shLhh", data[:14])
    if magic != b"LNC1":
        bad.append("bad magic %r" % magic)
    if vol != 0:
        bad.append("PBHGetVol gave %d" % vol)
    if err1 != 0:
        bad.append("the extended-block launch gave %d, not noErr" % err1)
    if psn == 0:
        bad.append("launchProcessSN was not filled in")
    if missing != -43:
        bad.append("the old-form launch of a name that is not there gave %d, not fnfErr (-43)" % missing)
try:
    b = open(os.path.join(work, "LAUNCH1B.result"), "rb").read()
except OSError:
    b = b""
if b != b"LNB1LNB1":
    bad.append("launch1b ran %d times (its file holds %r), not twice" % (len(b) // 4, b))
if os.path.exists(os.path.join(work, "LAUNCH1.after")):
    bad.append("the program went on after a launch without launchContinue succeeded")
if bad:
    print("FAIL: launch1")
    for x in bad:
        print("  " + x)
    sys.exit(1)
print("PASS: launch1")
