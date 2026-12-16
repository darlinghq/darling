#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the string traps fixture (strings1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 60:
    bad.append("the result record is %d bytes, not 60 (the application did not reach its end)" % len(data))
else:
    magic, stage, pad = struct.unpack(">4sHH", data[:8])
    c = struct.unpack(">5l", data[8:28])
    r = struct.unpack(">6l", data[28:52])
    u = struct.unpack(">2I", data[52:60])
    if magic != b"STR1":
        bad.append("bad magic %r" % magic)

    def expect(name, got, want):
        if got != want:
            bad.append("%s is %s, not %s" % (name, got, want))

    expect("_CmpString of Cafe and CAFE (case ignored)", c[0], 0)
    expect("_CmpString,CASE of Cafe and CAFE", c[1], 1)
    expect("_CmpString of two strings of different lengths", c[2], 1)
    expect("_CmpString,MARKS of cafe-acute and cafe (marks count)", c[3], 1)
    expect("_CmpString of cafe-acute and cafe (marks ignored)", c[4], 0)
    expect("_RelString of abc and abd", r[0], -1)
    expect("_RelString of abd and abc", r[1], 1)
    expect("_RelString of abc and ABC (case ignored)", r[2], 0)
    expect("_RelString,CASE of abc and ABC", r[3], 1)
    expect("_RelString of the ligature ae and a", r[4], 1)
    expect("_RelString of the ligature ae and b (ae is above b by its code once it is made upper case)", r[5], 1)
    expect("_UprString of abc-e-acute (the marks stay)", "%08x" % u[0], "41424383")
    expect("_UprString,MARKS of abc-e-acute (the marks go)", "%08x" % u[1], "41424345")
    expect("the last check reached", stage, 5)
if bad:
    print("FAIL: strings1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: strings1")
