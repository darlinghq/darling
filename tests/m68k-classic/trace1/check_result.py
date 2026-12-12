#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the trace1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, returned = struct.unpack(">4sH", data[:6])
    if magic != b"TRC1":
        bad.append("bad magic %r" % magic)
    if returned != 1:
        bad.append("_FlushCodeCache did not return")
    # the engine's trap trace names the trap and says how it is served: a line such as "0xA0BD  classic  count=1  FlushCodeCache"
    try:
        lines = [l.split() for l in open(log, errors="replace") if l.strip().startswith("0xA0BD")]
    except OSError:
        lines = []
    if not lines:
        bad.append("the trace has no line for trap 0xA0BD")
    elif lines[0][1:2] == ["unknown"] or "FlushCodeCache" not in lines[0]:
        bad.append("the trace line for 0xA0BD does not name the trap: %s" % " ".join(lines[0]))
if bad:
    print("FAIL: trace1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: trace1")
