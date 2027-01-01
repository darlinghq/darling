#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the report of a run of the fixture report1: usage check_result.py LOG EXIT_STATUS KIND (fline or unserved).
Prints PASS or FAIL lines and exits 0 or 1."""
import re
import sys

path, rc, kind = sys.argv[1], int(sys.argv[2]), sys.argv[3]
log = open(path, "rb").read().decode("utf-8", "replace")
want = [
    r"D0-D7:(?: [0-9a-f]{8}){3} cafef00d",
    r"A0-A7:(?: [0-9a-f]{8}){3} 12345678",
    r"trap InitGraf from 0x[0-9a-f]{8} \(CODE 1:0x",
]
if kind == "fline":
    want += [r"took exception vector 11 at pc 0x[0-9a-f]{8} \(CODE 1:0x", r"instruction words at 0x[0-9a-f]{8}: f4f8 4e71"]
else:
    want += [r"the trap SlotManager is not served yet \(pc 0x", r"instruction words at 0x[0-9a-f]{8}: a06e 4e71",
             r"trap SlotManager from 0x"]
bad = ["not in the report: %s" % w for w in want if not re.search(w, log)]
if rc == 0:
    bad.append("the launcher exited with status 0")
if bad:
    print("FAIL: report1 (%s)" % kind)
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: report1 (%s)" % kind)
