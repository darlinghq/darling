#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the CustomGetFile fixture (sf3): usage check_result.py RESULT [EXIT_STATUS]. Prints PASS or FAIL lines and exits 0 or 1.
While the dialog hook runs, the
StandardFileReply the hook gets as its data pointer describes the selection (Inside Macintosh: Files, Standard File Package: sfFile, sfIsFolder, sfIsVolume):
on the first call it has the folder shown as the parent of sfFile (a volume and directory, not zero) and the first item of the list, the folder "AAfolder",
as the selection, with sfIsFolder set; it is that again after the user went down the list and back. The user cancelled, so sfGood is 0."""
import struct
import sys

path = sys.argv[1]
rc = int(sys.argv[2]) if len(sys.argv) > 2 else 0
bad = []
try:
    d = open(path, "rb").read()
except OSError:
    d = b""
if len(d) != 56:
    print("FAIL: sf3")
    print("  the result record is %d bytes, not 56 (the application did not reach its dialog)" % len(d))
    sys.exit(1)
u16 = lambda at: struct.unpack(">H", d[at:at + 2])[0]
s16 = lambda at: struct.unpack(">h", d[at:at + 2])[0]
u32 = lambda at: struct.unpack(">I", d[at:at + 4])[0]
if d[:4] != b"SFP3":
    bad.append("bad magic %r" % d[:4])
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
if u16(4) != 2:
    bad.append("the application stopped at step %d" % u16(4))
if s16(12) == 0 or u32(14) == 0:
    bad.append("first hook call: sfFile has vRefNum %d and parID %d (the folder shown is its parent)" % (s16(12), u32(14)))
if d[18] != 8 or d[19] != 1:
    bad.append("first hook call: sfFile.name has %d characters and sfIsFolder %d (AAfolder, the first item, is selected)" % (d[18], d[19]))
name = d[23:23 + d[22]]
if name != b"AAfolder" or d[20] != 8 or d[21] != 1:
    bad.append("hook after the selection: sfFile.name is %r, sfIsFolder %d (the folder AAfolder is selected)" % (name, d[21]))
if u16(54) != 0:
    bad.append("sfGood is %d, not 0 (the user cancelled)" % u16(54))
if bad:
    print("FAIL: sf3")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sf3")
