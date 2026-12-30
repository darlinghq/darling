#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the setwincolor1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, window, refcon, control_refcon = struct.unpack(">4sLLL", data)
    if control_refcon != 0x0badcafe:
        bad.append("GetCRefCon of the control after SetControlColor gave 0x%08x, not the refCon 0x0badcafe" % control_refcon)
    if magic != b"SWC1":
        bad.append("bad magic %r" % magic)
    if window == 0:
        bad.append("NewCWindow gave NIL")
    if refcon != 0x12345678:
        bad.append("GetWRefCon of the window after SetWinColor gave 0x%08x, not the refCon 0x12345678" % refcon)
if bad:
    print("FAIL: setwincolor1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: setwincolor1")
