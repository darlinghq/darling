#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the ShowHide fixture (showhide1): usage check_result.py RESULT EXIT_STATUS.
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
if len(data) != 16:
    bad.append("the result record is %d bytes, not 16 (the application did not reach its end)" % len(data))
else:
    magic, stage, pad = struct.unpack(">4sHH", data[:8])
    vis = list(data[8:14])
    if magic != b"SHW1":
        bad.append("bad magic %r" % magic)
    if vis != [0, 1, 1, 0, 0, 1]:
        bad.append("the visible byte of the window record is %s after NewWindow(invisible), ShowHide(TRUE), ShowHide(TRUE), ShowHide(FALSE), "
                   "ShowHide(FALSE), ShowHide(TRUE); expected 0, 1, 1, 0, 0, 1" % vis)
    if stage != 5:
        bad.append("the last check reached is %d, not 5" % stage)
if bad:
    print("FAIL: showhide1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: showhide1")
