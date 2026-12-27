#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the dlgfont1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, *fonts = struct.unpack(">4s4h", data)
    if magic != b"DLF1":
        bad.append("bad magic %r" % magic)
    for stored, got in zip((0, 4, 3, 0), fonts):
        if got != stored:
            bad.append("the port of a dialog made with DlgFont %d has the font %d" % (stored, got))
if bad:
    print("FAIL: dlgfont1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: dlgfont1")
