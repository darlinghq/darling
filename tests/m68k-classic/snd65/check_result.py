#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the System beep fixture (snd65): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 28:
    bad.append("the result record is %d bytes, not 28 (the application did not reach its end)" % len(data))
else:
    magic, get_h, get_err, get1_h, get1_err, size, new, play, play_nil, after = struct.unpack(">4sIhIhIhhhH", data)
    if magic != b"SND6":
        bad.append("bad magic %r" % magic)
    if get_h == 0 or get_err != 0:
        bad.append("GetResource('snd ', 65) gave handle 0x%x and ResError %d, not a handle and noErr" % (get_h, get_err))
    if get1_h != 0 or get1_err != -192:
        bad.append("Get1Resource('snd ', 65) gave handle 0x%x and ResError %d: only the application's own file is searched, so NIL and resNotFound (-192)" % (get1_h, get1_err))
    if size < 42:
        bad.append("the resource is %d bytes, less than a format 1 header, command and sound header" % size)
    if new != 0:
        bad.append("SndNewChannel gave %d" % new)
    if play != 0:
        bad.append("SndPlay on a channel gave %d, not noErr" % play)
    if play_nil != 0:
        bad.append("SndPlay on a NIL channel gave %d, not noErr" % play_nil)
    if after != 0xABCD:
        bad.append("the program did not reach its end (marker 0x%04x)" % after)
if bad:
    print("FAIL: snd65")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: snd65")
