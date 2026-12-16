#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the colordlg1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 12:
    bad.append("the result record is %d bytes, not 12 (the application did not reach its end)" % len(data))
else:
    magic, dialog, refcon = struct.unpack(">4sLL", data)
    if magic != b"CDL1":
        bad.append("bad magic %r" % magic)
    if dialog == 0:
        bad.append("NewColorDialog gave NIL")
    if refcon != 0x12345678:
        bad.append("GetWRefCon of the dialog gave 0x%08x, not the refCon 0x12345678" % refcon)
if bad:
    print("FAIL: colordlg1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: colordlg1")
