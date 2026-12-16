#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the cdefpk1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, control, calls, first, hooks = struct.unpack(">4sLHHH", data[:14])
    if magic != b"CDP1":
        bad.append("bad magic %r" % magic)
    if hooks != 1:
        bad.append("the routine in the check-load vector unpacked the CDEF %d times, not once (the definition was loaded without it)" % hooks)
    if control == 0:
        bad.append("NewControl gave NIL")
    if calls < 1 or first != 3:
        bad.append("the control definition ran %d times with first message %d, not with initCntl (3)" % (calls, first))
if bad:
    print("FAIL: cdefpk1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cdefpk1")
