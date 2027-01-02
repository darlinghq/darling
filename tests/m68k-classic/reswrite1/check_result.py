#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the reswrite1 result record."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 64:
    bad.append("the result record is %d bytes, not 64" % len(data))
else:
    fields = struct.unpack(">4shhIhhhhIIhhhhIh2xII12x", data)
    magic, app_ref, first_err, first_handle, create_err, new_ref, open_err, second_err, second_handle, new_handle, add_err, write_err, reopen_ref, reopen_err, reopen_handle, reopen_get_err, reopen_size, reopen_value = fields
    if magic != b"RSW1":
        bad.append("bad magic %r" % magic)
    if app_ref == -1 or first_err != 0 or first_handle == 0:
        bad.append("initial Get1Resource: ref %d, error %d, handle %#x" % (app_ref, first_err, first_handle))
    if create_err != 0 or new_ref == -1 or open_err != 0:
        bad.append("create/open: create error %d, ref %d, open error %d" % (create_err, new_ref, open_err))
    if second_err != 0 or second_handle == 0:
        bad.append("Get1Resource after switching files: error %d, handle %#x" % (second_err, second_handle))
    if new_handle == 0 or add_err != 0 or write_err != 0:
        bad.append("new/add/write: handle %#x, add error %d, write error %d" % (new_handle, add_err, write_err))
    if reopen_ref == -1 or reopen_err != 0 or reopen_handle == 0 or reopen_get_err != 0:
        bad.append("reopen/get: ref %d, open error %d, handle %#x, get error %d" % (reopen_ref, reopen_err, reopen_handle, reopen_get_err))
    if reopen_size != 4 or reopen_value != 0x12345678:
        bad.append("reopened data: size %d, value %#x" % (reopen_size, reopen_value))
if bad:
    print("FAIL: reswrite1")
    for item in bad:
        print("  " + item)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line:
                print("  " + line.strip())
    except OSError:
        pass
    sys.exit(1)
print("PASS: reswrite1")
