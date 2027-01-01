#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the stale TextEdit selection fixture tesel1: usage check_result.py RESULT.
TESetJust and TECalText return for a record whose selection lies past the end of its text. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
stage = struct.unpack(">4sHH", data)[1] if len(data) == 8 and data[:4] == b"TES1" else -1
if stage != 3:
    print("FAIL: tesel1\n  the application stopped after call %d of 3 (1: TESetSelect, 2: TESetJust, 3: TECalText)" % stage)
    sys.exit(1)
print("PASS: tesel1")
