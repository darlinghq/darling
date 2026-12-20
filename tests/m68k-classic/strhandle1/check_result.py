#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the strhandle1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line:
                bad.append(line.strip())
    except OSError:
        pass
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 64:
    bad.append("the result record is %d bytes, not 64 (the application did not reach its end)" % len(data))
else:
    magic, handle, size_new, length, munger, size_munger = struct.unpack(">4sLLLlL", data[:24])
    text = data[24:48]
    size_set, dispose = struct.unpack(">Lh", data[48:54])
    if magic != b"STH1":
        bad.append("bad magic %r" % magic)
    if handle != 1:
        bad.append("NewString gave no handle")
    # "Remove ^0!" is 10 characters: the handle holds the length byte and the characters
    if size_new != 11:
        bad.append("GetHandleSize of the new string handle is %d, not 11 (the length byte and 10 characters)" % size_new)
    if length != 10:
        bad.append("the first byte of the string handle is %d, not the length 10" % length)
    # ^0 starts at offset 8 of the handle's data; "Disk" replaces it, so the replacement ends at offset 12
    if munger != 12:
        bad.append("Munger returned %d, not 12" % munger)
    if size_munger != 13:
        bad.append("GetHandleSize after Munger is %d, not 13" % size_munger)
    if text[:13] != b"\x0aRemove Disk!":
        bad.append("the handle holds %r after Munger, not the template with the name in place of ^0" % text[:13])
    if size_set != 3:
        bad.append("GetHandleSize after SetString is %d, not 3" % size_set)
    if dispose != 0:
        bad.append("DisposeHandle gave %d" % dispose)
if bad:
    print("FAIL: strhandle1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: strhandle1")
