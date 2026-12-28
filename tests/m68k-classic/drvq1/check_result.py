#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the drvq1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 24:
    bad.append("the result record is %d bytes, not 24 (the application did not reach its end)" % len(data))
else:
    magic, head, tail, qtype, drive, ref, fsid, size = struct.unpack(">4sLLHHHHL", data)
    if magic != b"DRQ1":
        bad.append("bad magic %r" % magic)
    if head == 0 or tail == 0:
        bad.append("DrvQHdr has qHead 0x%08x and qTail 0x%08x: the drive queue is empty" % (head, tail))
    if qtype != 1:
        bad.append("qType of the first element is %d, not 1" % qtype)
    if drive <= 2:
        bad.append("dQDrive of the startup volume is %d: 1 and 2 are the floppy drives" % drive)
    if ref < 0x8000:
        bad.append("dQRefNum %d is not a driver reference number (negative)" % ref)
    if fsid != 0:
        bad.append("dQFSID is %d, not 0 (HFS)" % fsid)
    if size == 0:
        bad.append("the size of the first drive is 0 blocks")
if bad:
    print("FAIL: drvq1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: drvq1")
