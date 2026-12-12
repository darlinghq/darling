#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the dialog input fixture dlgin1: usage check_result.py RESULT.
A modal dialog on the classic screen takes the keys typed into its edit text and the clicks on its buttons: the text of the edit item is "abc"
and ModalDialog gives item 1 (OK) for the first dialog and item 2 (Cancel) for the second. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, step, item1, item2, _pad = struct.unpack(">4sHHHH", data[:12])
    text = data[12:28]
    text = text[1:1 + text[0]] if text[0] <= 15 else b"?"
    if magic != b"DGI1":
        bad.append("bad magic %r" % magic)
    if step != 3:
        bad.append("the application stopped at step %d of 3" % step)
    if text != b"abc":
        bad.append("the edit text of the first dialog is %r, not 'abc' (the keys did not reach the dialog)" % text)
    if item1 != 1:
        bad.append("ModalDialog gave item %d for the click on OK, not 1" % item1)
    if item2 != 2:
        bad.append("ModalDialog gave item %d for the click on Cancel, not 2" % item2)
if bad:
    print("FAIL: dlgin1")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: dlgin1")
