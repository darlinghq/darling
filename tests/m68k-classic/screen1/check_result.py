#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the 1-bit screen fixture (screen1): usage check_result.py RESULT EXIT_STATUS [SHOT_LOG shot].
Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic, flags, rowbytes, bottom, right, buf0, buf20, copy_in, copy_out, text, pat = struct.unpack(">4sHHHHIIIIII", data[:36])
    if magic != b"SCR1":
        bad.append("bad magic %r" % magic)
    if flags != 0x0F:
        bad.append("flags 0x%04x, want 0x000f (screenBits.baseAddr set, ScrnBase and ScreenRow agree, the direct write reads back)" % flags)
    if rowbytes != (right + 15) // 16 * 2 or right <= 0 or bottom <= 0:
        bad.append("screenBits is %d x %d with %d bytes a row" % (right, bottom, rowbytes))
    if buf0 != 0xFFFFFFFF:
        bad.append("the first row of the application's own image is 0x%08x after FillRect through SetPortBits, not 0xFFFFFFFF" % buf0)
    if buf20 != 0:
        bad.append("row 20 of the application's own image is 0x%08x, not 0" % buf20)
    if copy_in != 0xFFFFFFFF:
        bad.append("the screen where CopyBits put the black rows is 0x%08x, not 0xFFFFFFFF" % copy_in)
    if pat != 0xAA55AA55:
        bad.append("GetPattern(128) has 0x%08x in its first four bytes, not 0xAA55AA55" % pat)
    if text == 0:
        bad.append("TextBox drew nothing into the lower right of the application's own image")
    if copy_out != 0:
        bad.append("the screen where CopyBits put the white rows is 0x%08x, not 0" % copy_out)
if len(sys.argv) > 4:
    log = open(sys.argv[3]).read().strip()
    if not log.startswith("ok"):
        bad.append("screenshot: " + (log or "no output"))
if bad:
    print("FAIL: screen1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: screen1")
