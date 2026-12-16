#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the procinfo1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, e1, e2 = struct.unpack(">4sHH", data[:8])
    spec, name = data[8:20], data[20:32]
    if magic != b"PIN1":
        bad.append("bad magic %r" % magic)
    if e1 != 0 or e2 != 0:
        bad.append("GetCurrentProcess gave %d, GetProcessInformation %d" % (e1, e2))
    else:
        want = b"\x09procinfo1"
        if spec[:10] != want:
            bad.append("the application file in processAppSpec is %r, not this program's own file procinfo1 (the launcher's file is not the application)" % bytes(spec[1:1 + spec[0]]))
        if name[:10] != want:
            bad.append("processName is %r, not procinfo1" % bytes(name[1:1 + name[0]]))
if bad:
    print("FAIL: procinfo1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: procinfo1")
