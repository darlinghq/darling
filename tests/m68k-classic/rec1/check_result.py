#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the record-handle fixture (rec1): usage check_result.py RESULT EXIT_STATUS.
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
    magic, flags, picsize, frame, picbytes, row0, telen, tetext, tebytes = struct.unpack(">4sHH8sIIH2xII", data)
    if magic != b"REC1":
        bad.append("bad magic %r" % magic)
    if flags != 0x3F:
        bad.append("flags 0x%04x, want 0x003f (a picture and a TextEdit record, the lock bit set by BSET survived the traps)" % flags)
    if struct.unpack(">4h", frame) != (0, 0, 16, 16):
        bad.append("picFrame read through the PicHandle is %r, not (0, 0, 16, 16)" % (struct.unpack(">4h", frame),))
    if picbytes < 10 or picsize != picbytes & 0xFFFF:
        bad.append("picSize read through the PicHandle is %d with a handle of %d bytes (the low 16 bits are the size)" % (picsize, picbytes))
    if row0 != 0xFFFF0000:
        bad.append("bytes 4 to 7 of row 0 of the image are 0x%08x after DrawPicture, not 0xFFFF0000" % row0)
    if telen != 5:
        bad.append("teLength read through the TEHandle is %d, not 5" % telen)
    if tetext != 0x48656C6C:
        bad.append("the text read through the text handle begins 0x%08x, not 'Hell'" % tetext)
    if tebytes != 5:
        bad.append("GetHandleSize of the text handle is %d, not 5" % tebytes)
if bad:
    print("FAIL: rec1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: rec1")
