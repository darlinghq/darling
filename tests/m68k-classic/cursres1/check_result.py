#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the GetCursor Resource Manager fixture."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 24:
    bad.append("the result record is %d bytes, not 24" % len(data))
else:
    magic, cursor_h, cursor_err, first_word, hot_v, hot_h, resource_h, resource_err = struct.unpack(">IIhhhhIh", data[:22])
    if magic != 0x43555231:
        bad.append("bad magic 0x%08x" % magic)
    if cursor_h == 0:
        bad.append("GetCursor(128) returned NIL")
    if cursor_err != 0:
        bad.append("GetCursor(128) left ResError %d, not noErr" % cursor_err)
    if first_word != 0x1234:
        bad.append("cursor data begins 0x%04x, not resource bytes 0x1234" % (first_word & 0xffff))
    if (hot_v, hot_h) != (0x1357, 0x2468):
        bad.append("cursor hot spot is (0x%04x, 0x%04x), not resource bytes (0x1357, 0x2468)" % (hot_v & 0xffff, hot_h & 0xffff))
    if resource_h == 0 or resource_err != 0:
        bad.append("GetResource('CURS', 128) returned 0x%x with ResError %d" % (resource_h, resource_err))
    if cursor_h != resource_h:
        bad.append("GetCursor returned handle 0x%x, not GetResource's resource handle 0x%x" % (cursor_h, resource_h))
if bad:
    print("FAIL: cursres1")
    for item in bad:
        print("  " + item)
    sys.exit(1)
print("PASS: cursres1")
