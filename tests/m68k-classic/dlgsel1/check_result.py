#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the dlgsel1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
    magic, hit, first, selected = struct.unpack(">4sH8s8s", data)
    first, selected = (s[1:1 + min(s[0], 7)] for s in (first, selected))
    if magic != b"DSL1":
        bad.append("bad magic %r" % magic)
    if hit != 1:
        bad.append("DialogSelect named item %d for the key, not the edit text (1)" % hit)
    if first != b"zhello":
        bad.append("the text after the first key is %r, not 'zhello' (the text was selected)" % first)
    if selected != b"z":
        bad.append("the text after SelIText and a key is %r, not 'z'" % selected)
if bad:
    print("FAIL: dlgsel1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: dlgsel1")
