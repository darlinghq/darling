#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Toolbox fixture (tb1): usage check_result.py RESULT EXIT_STATUS.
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
if len(data) != 52:
    bad.append("the result record is %d bytes, not 52 (the application did not reach its end)" % len(data))
else:
    magic, stage, found1, win, storage, portrect, evt1, out, srcd, dstd, found2, found3, front = struct.unpack(">4sHHII8sI8sIIHHI", data)
    if magic != b"TB1 ":
        bad.append("bad magic %r" % magic)
    if out != b"ABCDZZZZ":
        bad.append("UnpackBits with flagged pointers wrote %r, not ABCDZZZZ" % out)
    if srcd != 0x80000007 or dstd != 0x80000008:
        bad.append("the pointers after UnpackBits advanced by 0x%08x and 0x%08x, not by 7 and 8 with the flag byte 0x80 kept" % (srcd, dstd))
    if not found1 or evt1 != win:
        bad.append("the update event of the new window: found %d, message 0x%08x, not the window 0x%08x" % (found1, evt1, win))
    if not found2:
        bad.append("InvalRect on the current port did not put the rectangle in the update region of the window")
    if found3:
        bad.append("InvalRect then ValidRect of the same rectangle left the rectangle in the update region")
    if win != storage:
        bad.append("NewWindow with storage 0x%08x returned 0x%08x, not the storage" % (storage, win))
    if struct.unpack(">4h", portrect) != (0, 0, 100, 140):
        bad.append("portRect read from the storage is %r, not (0, 0, 100, 140)" % (struct.unpack(">4h", portrect),))
    if front != storage:
        bad.append("FrontWindow is 0x%08x after a window was made behind all, not window A 0x%08x" % (front, storage))
if bad:
    print("FAIL: tb1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: tb1")
