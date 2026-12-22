#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the dlgitem1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 22:
    bad.append("the result record is %d bytes, not 22 (the application did not reach its end)" % len(data))
else:
    magic, dialog, proc, got, itype, calls, item = struct.unpack(">4sLLLHHH", data)
    if magic != b"DLI1":
        bad.append("bad magic %r" % magic)
    if dialog == 0:
        bad.append("NewDialog gave NIL")
    if got != proc:
        bad.append("GetDialogItem gave the item 0x%08x, not the procedure 0x%08x that SetDialogItem was given" % (got, proc))
    if itype & 0x7F != 0:
        bad.append("GetDialogItem gave the item type %d, not userItem (0)" % itype)
    if calls < 1 or item != 1:
        bad.append("the user item procedure ran %d times, last with item %d, not for item 1 after the item was set again" % (calls, item))
if bad:
    print("FAIL: dlgitem1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: dlgitem1")
