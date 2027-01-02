#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window-storage port fixture (wstorport1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS
or FAIL lines and exits 0 or 1. The model is only named in the messages."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
model = sys.argv[3] if len(sys.argv) > 3 else "?"
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, storage, getport, theport, calls, kept, cleared, drawn, pen, done, sized = struct.unpack(">4s10H", data[:24])
    for ok, msg in (
        (magic == b"WSP1", "bad magic %r" % magic),
        (storage == 1, "NewWindow did not give the program's storage back as the window"),
        (getport == 1, "GetPort did not give the storage that SetPort was given"),
        (theport == 1, "the thePort global does not hold the storage that SetPort was given"),
        (calls == 1, "CopyBits called the bits procedure stored into the storage's grafProcs %d times, not once" % calls),
        (kept == 1, "the storage's grafProcs does not hold the program's QDProcs record after the copy"),
        (cleared == 0, "CopyBits called the bits procedure %d times after grafProcs was cleared" % cleared),
        (drawn == 1, "CopyBits with no bits procedure did not draw the block"),
        (pen == 1, "GetPen does not give the pen location stored into the storage"),
        (sized == 1, "a port rectangle of a new size stored into the storage did not resize the window (visible region and rectangle)"),
        (done == 1, "the application did not reach its end"),
    ):
        if not ok:
            bad.append(msg)
if bad:
    print("FAIL: wstorport1 (%s)" % model)
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: wstorport1 (%s)" % model)
