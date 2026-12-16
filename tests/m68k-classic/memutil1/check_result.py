#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Memory Manager Utilities fixture (memutil1): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL
lines and exits 0 or 1. The expected results are those of Inside Macintosh: Memory ("Memory Manager Utilities") and Inside Macintosh: Text
(NumToString, StringToNum), and nilHandleErr (-109) for a NIL handle."""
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
    (magic, p2h_size, p2h, h2h_size, h2h, diff, pah_size, pah, hah_size, p2x_size, nil_err, num2str, str2num, errs) = struct.unpack(
        ">4sH8sH8sHH10sHHh8sih", data[:58])
    if magic != b"MUT1":
        bad.append("bad magic %r" % magic)
    if (p2h_size, p2h) != (8, b"ABCDEFGH"):
        bad.append("PtrToHand made a handle of %d bytes holding %r, not 8 bytes 'ABCDEFGH'" % (p2h_size, p2h))
    if (h2h_size, h2h) != (8, b"ABCDEFGH"):
        bad.append("HandToHand made a handle of %d bytes holding %r, not a copy of the 8 bytes" % (h2h_size, h2h))
    if diff != 1:
        bad.append("HandToHand returned the same handle, not a new one")
    if (pah_size, pah) != (10, b"ABCDEFGHXY"):
        bad.append("PtrAndHand left %d bytes %r, not 'ABCDEFGHXY'" % (pah_size, pah))
    if hah_size != 18:
        bad.append("HandAndHand left %d bytes, not 18" % hah_size)
    if p2x_size != 5:
        bad.append("PtrToXHand left the handle at %d bytes, not 5" % p2x_size)
    if nil_err != -109:
        bad.append("HandToHand of a NIL handle gave %d, not nilHandleErr (-109)" % nil_err)
    if num2str[:7] != b"\x06-12345":
        bad.append("NumToString of -12345 gave %r, not the Pascal string '-12345'" % num2str[:7])
    if str2num != -4321:
        bad.append("StringToNum of '-4321' gave %d" % str2num)
    if errs != 0:
        bad.append("the calls that should succeed returned error codes adding up to %d" % errs)
if bad:
    print("FAIL: memutil1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: memutil1")
