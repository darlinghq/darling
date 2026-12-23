#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the own-port fixture (portprocs1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS or FAIL
lines and exits 0 or 1. The model is only named in the messages."""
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
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    magic, inport, textcalls, sameport, penv, penh, getport, rectcalls, stray = struct.unpack(">4s3H2h3H", data[:20])
    for ok, msg in (
        (magic == b"PPR1", "bad magic %r" % magic),
        (inport == 1, "the TextEdit record's inPort is not the address of the program's port"),
        (textcalls >= 1, "TEInsert did not call the text procedure of the record's port"),
        (sameport == 1, "thePort was not the program's port in its text procedure"),
        (penv > 20 and penv <= 80 and 30 <= penh < 200, "the pen in the port's record was (%d, %d), not inside the record's rectangle" % (penv, penh)),
        (getport == 1, "GetPort after SetPort did not give the program's port"),
        (rectcalls >= 1, "TEInsert did not call the rectangle procedure of the record's port"),
        (stray == 1, "the traps after the port's grafProcs field came to hold no address did not return"),
    ):
        if not ok:
            bad.append(msg)
if bad:
    print("FAIL: portprocs1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: portprocs1")
