#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the old-record fixture pbrec1: usage check_result.py RESULT.
The old File Manager calls fill the parameter blocks of Inside Macintosh: Files (IOParam 50 bytes, FileParam 80, the catalog record 108) and return names
in a Str31; a program keeps them in a stack frame, and what follows is other data of the program. The record holds, for each case, the error word, the
number of guard bytes (after the parameter block and after the 32-byte name buffer) that were changed, and the longest name length byte seen.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

CASES = (("PBOpen", 6, 0), ("PBGetFInfo by index", 12, -43), ("PBGetCatInfo by index", 18, -43), ("PBGetVol", 24, 0), ("PBCreate", 30, 0),
         ("PBDelete", 36, 0))
bad = []
try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 42:
    bad.append("the result record is %d bytes, not 42 (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    if magic != b"PBR1":
        bad.append("bad magic %r" % magic)
    if stage != 9:
        bad.append("the application stopped at stage %d of 9" % stage)
    for label, off, want in CASES:
        err, changed, longest = struct.unpack(">hHH", data[off:off + 6])
        if err != want:
            bad.append("%s answered %d, expected %d" % (label, err, want))
        if changed != 0:
            bad.append("%s changed %d guard bytes after its parameter block or its Str31 name buffer" % (label, changed))
        if longest > 31:
            bad.append("%s left a name with length byte %d in a Str31 buffer" % (label, longest))
    # the directory holds a file whose name has 40 characters: the indexed calls return it cut to the 31 characters of a Str31
    for label, off, _ in CASES[1:3]:
        longest = struct.unpack(">H", data[off + 4:off + 6])[0]
        if longest != 31:
            bad.append("%s: the longest name returned has length %d (31 expected: the 40-character name, cut)" % (label, longest))
if bad:
    print("FAIL: pbrec1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: pbrec1")
