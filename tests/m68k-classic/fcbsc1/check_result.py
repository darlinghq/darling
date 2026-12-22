#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the fcbsc1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1. PBGetFCBInfo on the
reference number of the application's resource file answers noErr (Inside Macintosh: Files, "PBGetFCBInfo") and the name of the application's
file, which opens with PBHOpen by the volume, the folder (ioFCBParID) and that name."""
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
if len(data) != 16:
    bad.append("the result record is %d bytes, not 16 (the application did not reach its end)" % len(data))
else:
    magic, err, name, open_err = struct.unpack(">4sh8sh", data)
    if magic != b"FSC1":
        bad.append("bad magic %r" % magic)
    if err != 0:
        bad.append("PBGetFCBInfo of the resource file gave %d, not noErr (the file the resource file was opened from is gone: fnfErr, -43)" % err)
    elif name[0] == 0:
        bad.append("PBGetFCBInfo gave an empty name")
    elif name[1:1 + name[0]] != b"fcbsc1":
        bad.append("PBGetFCBInfo gave the name %r, not the application file's own, fcbsc1 (the resource fork came from a sidecar: it "
                   "stands for the application file)" % name[1:1 + name[0]])
    elif open_err != 0:
        bad.append("PBHOpen of the file by the volume, folder and name that PBGetFCBInfo gave answered %d, not noErr" % open_err)
if bad:
    print("FAIL: fcbsc1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: fcbsc1")
