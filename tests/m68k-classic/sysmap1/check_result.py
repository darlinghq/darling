#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the sysmap1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, sysmap, serr, sfile, aerr, afile, berr = struct.unpack(">4sHhLhLh", data[:20])
    if magic != b"SMP1":
        bad.append("bad magic %r" % magic)
    if sysmap == 0:
        bad.append("SysMap is 0: no System file reference number")
    if serr != 0 or sfile == 0:
        bad.append("PBGetFCBInfo for SysMap (%d) gave error %d, file number %d" % (sysmap, serr, sfile))
    if aerr != 0 or afile == 0:
        bad.append("PBGetFCBInfo for CurApRefNum gave error %d, file number %d" % (aerr, afile))
    if berr != -51:
        bad.append("PBGetFCBInfo for a reference number nothing has open gave %d, not rfNumErr (-51)" % berr)
if bad:
    print("FAIL: sysmap1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sysmap1")
