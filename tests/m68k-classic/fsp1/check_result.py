#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fsp1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, mnew, create, mold, ftype, opn, delete, gone = struct.unpack(">4shhhLhhh", data[:20])
    if magic != b"FSP1":
        bad.append("bad magic %r" % magic)
    if mnew != -43:
        bad.append("FSMakeFSSpec for a file that does not exist gave %d, not fnfErr" % mnew)
    if create != 0 or mold != 0:
        bad.append("FSpCreate gave %d, FSMakeFSSpec for the new file %d" % (create, mold))
    if ftype != 0x54455854:
        bad.append("FSpGetFInfo gave the file type %08x, not TEXT" % ftype)
    if opn != 0 or delete != 0:
        bad.append("FSpOpenDF gave %d, FSpDelete %d" % (opn, delete))
    if gone != -43:
        bad.append("FSMakeFSSpec after the delete gave %d, not fnfErr" % gone)
if bad:
    print("FAIL: fsp1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: fsp1")
