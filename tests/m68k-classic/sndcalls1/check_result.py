#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the sndcalls1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines."""
import struct
import sys

# the field, the value it must have, and what a wrong value means
FIELDS = [
    ("noblock", 0xFFCE, "SPBRecordToFile without a parameter block did not answer paramErr"),
    ("nodevice", 0x8001, "SPBRecordToFile for a device that is not open did not answer badComponentInstance"),
    ("sndrecord", 0xF82C, "SndRecordToFile without an input device did not answer -2004"),
    ("output1", 0x00800080, "the output volume set with the $0024 selector was not read with the $0018 one"),
    ("output2", 0x00400040, "the output volume set with the $0018 selector was not read with the $0024 one"),
    ("beep1", 0x00800080, "the alert volume set with the $0024 selector was not read with the $0018 one"),
    ("beep2", 0x00400040, "the alert volume set with the $0018 selector was not read with the $0024 one"),
    ("moved", 0, "a call did not take its parameters off the stack"),
]

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
size = 4 * (len(FIELDS) + 1)
if len(data) != size:
    bad.append("the result record is %d bytes, not %d (the application did not reach its end)" % (len(data), size))
elif data[:4] != b"SCL1":
    bad.append("bad magic %r" % data[:4])
else:
    for (name, want, meaning), got in zip(FIELDS, struct.unpack(">%dL" % len(FIELDS), data[4:])):
        # without an output device Get and Set answer an error and Get stores -1; the program preset -2, so the call was made
        if name.startswith("output") and got == 0xFFFFFFFF:
            continue
        if got != want:
            bad.append("%s (%s is 0x%x, not 0x%x)" % (meaning, name, got, want))
if bad:
    print("FAIL: sndcalls1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sndcalls1")
