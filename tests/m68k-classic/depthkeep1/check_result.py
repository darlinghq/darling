#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks one launch of depthkeep1: usage check_result.py RESULT LOG LABEL FOUND CALLS WIDTH NOTE. The program found the screen at FOUND bits,
called SetDepth CALLS times (0: it had its 8 bits already), had 8 bits after that and FOUND again at the end, on a screen WIDTH wide. NOTE yes: the
launcher's line says that the depth is the remembered one; no: it does not. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, log, label, found, calls, width, note = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6]), sys.argv[7]
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
text = open(log, "r", errors="replace").read()
if len(data) != 16 or data[:4] != b"DKP1":
    bad.append("no result record (%d bytes): the application did not reach its end" % len(data))
else:
    got = struct.unpack(">HHHHhH", data[4:])
    for name, value, want in zip(("depth after InitGraf", "depth after the switch", "depth at the end", "number of SetDepth calls", "OSErr of SetDepth",
                                  "width of the screen"), got, (found, 8, found, calls, 0, width)):
        if value != want:
            bad.append("the %s is %d, not %d" % (name, value, want))
if ("it switched to that depth when it ran before" in text) != (note == "yes"):
    bad.append("the launcher's line %s that the depth is a remembered one" % ("does not say" if note == "yes" else "says"))
print(("FAIL: %s" if bad else "PASS: %s") % label)
for b in bad:
    print("  " + b)
sys.exit(1 if bad else 0)
