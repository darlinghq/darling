#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the Device Manager fixture devmgr3: usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

# what each word of the record is, and its value (Inside Macintosh: Devices)
CHECKS = [
    ('DriverInstall unit 48 (past the table)', -21),
    ('DriverInstall of a positive number', -21),
    ('DriverRemove of an empty unit', -22),
    ('DriverInstall -41', 0),
    ('unit table entry set', 1),
    ('dCtlRefNum', -41),
    ('dCtlFlags: dRAMBased alone', 64),
    ('dCtlDriver clear', 1),
    ('PBStatus before the driver is open', -28),
    ('OpenDriver by name', 0),
    ('ioRefNum of the open', -41),
    ('dOpened set', 1),
    ('status call reaching the driver', 0),
    ("the driver's answer", 4660),
    ('DriverRemove of an open driver', -25),
    ('CloseDriver', 0),
    ('DCE stays after the close', 1),
    ('dOpened clear', 1),
    ('dCtlDriver unchanged', 1),
    ('PBStatus after the close', -28),
    ('DriverRemove', 0),
    ('unit table entry clear', 1),
    ('DriverInstallReserveMem (bit 10) -42', 0),
    ('open of a driver that is a pointer', 0),
    ('its ioRefNum', -42),
    ('status call reaching it', 4660),
    ('its close', 0),
    ('its DriverRemove', 0),
]

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 6 + 2 * len(CHECKS) or data[:4] != b"DEV3":
    bad.append("no result record (%d bytes): the application did not reach its end" % len(data))
else:
    count = struct.unpack(">H", data[4:6])[0]
    if count != len(CHECKS):
        bad.append("%d results, not %d" % (count, len(CHECKS)))
    for (name, want), got in zip(CHECKS, struct.unpack(">%dh" % len(CHECKS), data[6:])):
        if got != want:
            bad.append("%s: %d, not %d" % (name, got, want))
if bad:
    print("FAIL: devmgr3")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: devmgr3")
