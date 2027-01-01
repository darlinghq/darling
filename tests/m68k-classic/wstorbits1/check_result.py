#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the window-storage BitMap fixture (wstorbits1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS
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
    magic, storage, inside, outside, calls, drawn, done = struct.unpack(">4s6H", data[:16])
    for ok, msg in (
        (magic == b"WSB1", "bad magic %r" % magic),
        (storage == 1, "NewWindow did not give the program's storage back as the window"),
        (inside == 1, "the block copied into w^.portBits is not black inside the clipRgn"),
        (outside == 0, "the block copied into w^.portBits is black outside the clipRgn (the copy was not clipped to the port)"),
        (calls == 1, "CopyBits into w^.portBits called the port's bits procedure %d times, not once" % calls),
        (drawn == 0, "CopyBits into w^.portBits drew although the port's bits procedure draws nothing"),
        (done == 1, "the application did not reach its end"),
    ):
        if not ok:
            bad.append(msg)
if bad:
    print("FAIL: wstorbits1 (%s)" % model)
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: wstorbits1 (%s)" % model)
