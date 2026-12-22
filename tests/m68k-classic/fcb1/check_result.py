#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fcb1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    magic, ref, flnm, eof, vptr, qhead, defvcb, dirid, name, length, vsig, after, table, fcblen = struct.unpack(">4sHLLLLLLLHHLLH", data)
    if magic != b"FCB1":
        bad.append("bad magic %r" % magic)
    if ref < 2:
        bad.append("the reference number is %d" % ref)
    if flnm == 0:
        bad.append("fcbFlNm of the open file's block is 0: FCBSPtr + the reference number is not its block")
    if eof != 10:
        bad.append("fcbEOF is %d, not the 10 bytes of the file" % eof)
    if vptr == 0 or vptr != qhead or vptr != defvcb:
        bad.append("fcbVPtr 0x%08x, the head of VCBQHdr 0x%08x and DefVCBPtr 0x%08x are not one volume control block" % (vptr, qhead, defvcb))
    if vsig != 0x4244:
        bad.append("vcbSigWord of the volume is 0x%04x, not 0x4244" % vsig)
    if dirid == 0:
        bad.append("fcbDirID is 0")
    if name != 0x0B666362:
        bad.append("fcbCName starts with 0x%08x, not the length 11 and 'fcb'" % name)
    if length != 0x1880:
        bad.append("the first word of the table is 0x%04x, not its length 0x1880 (FCBSPtr is 0x%08x)" % (length, table))
    if fcblen != 94:
        bad.append("FSFCBLen is %d, not 94, the size of a file control block of the table" % fcblen)
    if after != 0:
        bad.append("fcbFlNm is 0x%08x after Close, not 0" % after)
if bad:
    print("FAIL: fcb1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: fcb1")
