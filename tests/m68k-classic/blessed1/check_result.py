#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the blessed1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, verr, blessed, werr, wd = struct.unpack(">4shLhh", data[:14])
    if magic != b"BLS1":
        bad.append("bad magic %r" % magic)
    if verr != 0:
        bad.append("PBHGetVInfo gave %d" % verr)
    elif blessed == 0:
        bad.append("the volume has no System Folder (ioVFndrInfo[0] is 0)")
    elif werr != 0 or wd == -100 or wd == 0:
        bad.append("PBOpenWD for the System Folder gave error %d, reference number %d" % (werr, wd))
if bad:
    print("FAIL: blessed1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: blessed1")
