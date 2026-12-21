#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the openrf1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, ref, err, ref2, err2, ref3, app, cur, cnt1, cnt2 = struct.unpack(">4shhhhhhhhh", data[:22])
    if magic != b"ORF1":
        bad.append("bad magic %r" % magic)
    if ref == -1 or err != 0:
        bad.append("OpenRFPerm of a file with a resource fork gave %d with ResError %d" % (ref, err))
    if ref3 == -1:
        bad.append("OpenResFile of a file with a resource fork gave -1")
    elif ref3 != ref:
        bad.append("OpenResFile of a file whose resource fork was open already gave %d, not the number %d of the open fork" % (ref3, ref))
    if cur != app:
        bad.append("OpenResFile of an open resource fork made file %d the current resource file; it must not change it (%d)" % (cur, app))
    if cnt1 != cnt2:
        bad.append("CountResources of STR gave %d after the first open and %d after the second: the fork was opened twice" % (cnt1, cnt2))
    if cnt1 < 1:
        bad.append("CountResources of STR gave %d after the first open: the resource of the file was not found" % cnt1)
    if ref2 != -1 or err2 != -43:
        bad.append("OpenResFile of a file that is not there gave %d and ResError %d, not -1 and fnfErr (-43)" % (ref2, err2))
if bad:
    print("FAIL: openrf1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: openrf1")
