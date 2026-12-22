#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the TextEdit alignment fixture tejust1: usage check_result.py RESULT.
TESetJust draws nothing: a pixel painted black before the call is still black. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

try:
    data = open(sys.argv[1], "rb").read()
except OSError:
    data = b""
if len(data) != 8 or data[:4] != b"TEJ1":
    print("FAIL: tejust1\n  no result record")
    sys.exit(1)
stage, black = struct.unpack(">HH", data[4:])
if stage != 2 or black != 1:
    print("FAIL: tejust1\n  stage %d (want 2), pixel still black %d (want 1)" % (stage, black))
    sys.exit(1)
print("PASS: tejust1")
