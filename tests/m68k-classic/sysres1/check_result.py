#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the System resources fixture (sysres1): usage check_result.py RESULT EXIT_STATUS OWN_DLOG (0 or 1: the
application has a DLOG -3999 of its own). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, own = sys.argv[1], int(sys.argv[2]), sys.argv[3] == "1"
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 46:
    bad.append("the result record is %d bytes, not 46 (the application did not reach its end)" % len(data))
else:
    magic = data[:4]
    put, get = struct.unpack(">4h", data[4:12]), struct.unpack(">4h", data[12:20])
    get_put, get1_put, get_pat, get1_pat, count, missing_err, missing_h, get1_err = struct.unpack(">IIIIHhIh", data[20:46])
    if magic != b"SYR1":
        bad.append("bad magic %r" % magic)
    want = (0, 0, 100, 200) if own else (0, 0, 176, 348)
    if put != want:
        bad.append("DLOG -3999 is %r, not %r (%s)" % (put, want, "the application's own wins" if own else "the SFPutFile dialog's size"))
    if get != (0, 0, 162, 348):
        bad.append("DLOG -4000 is %r, not the SFGetFile dialog's (0, 0, 162, 348)" % (get,))
    if get_put == 0:
        bad.append("GetResource('DLOG', -3999) gave no handle")
    if (get1_put != 0) != own:
        bad.append("Get1Resource('DLOG', -3999) gave %s: only the application's own resource file is searched" % ("a handle" if get1_put else "no handle"))
    if get_pat == 0 or count != 38:
        bad.append("GetResource('PAT#', 0) gave handle 0x%x with %d patterns, not the list of 38" % (get_pat, count))
    if get1_pat != 0 or get1_err != -192:
        bad.append("Get1Resource('PAT#', 0) gave handle 0x%x and ResError %d, not NIL and resNotFound (-192)" % (get1_pat, get1_err))
    if missing_h != 0 or missing_err != -192:
        bad.append("GetResource('DLOG', -3998) gave handle 0x%x and ResError %d, not NIL and resNotFound (-192)" % (missing_h, missing_err))
if bad:
    print("FAIL: sysres1 (%s)" % ("own DLOG" if own else "no DLOG of its own"))
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sysres1 (%s)" % ("own DLOG" if own else "no DLOG of its own"))
