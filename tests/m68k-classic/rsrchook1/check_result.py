#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the rsrchook1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG RSRC SIZE_FLAGS. RSRC is the resource file of the
fixture (the first long of its header is what the map's first long must be) and SIZE_FLAGS is the SIZE flags in hex (4000: 24-bit addressing, no
segment). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log, rsrc, flags = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5]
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
data_offset = struct.unpack(">L", open(rsrc, "rb").read(4))[0]
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end)" % len(data))
else:
    magic, calls, b128, b130, attr, noload_empty, raw, unpacked, dataoff, ref_id, noload_calls, load_calls, load_b, seg = struct.unpack(
        ">4sLBBBB4s4sLHHHBxL", data[:36])
    if magic != b"RHK2":
        bad.append("bad magic %r" % magic)
    if b128 != 0x5A:
        bad.append("the resource whose routine called the default routine and changed it starts with 0x%02x, not 0x5a" % b128)
    if b130 != 0x43:
        bad.append("a routine that chains to the default routine left the resource starting with 0x%02x, not 0x43" % b130)
    if attr != 0x20:
        bad.append("the attribute byte of the reference was 0x%02x, not 0x20 (resPurgeable)" % attr)
    if ref_id != 129:
        bad.append("the ID in the reference was %d, not 129" % ref_id)
    if dataoff != data_offset:
        bad.append("the first long of the map was %d, not the offset of the data in the file, %d" % (dataoff, data_offset))
    if raw != bytes([0x10, 0x20, 0x30, 0x40]):
        bad.append("the packed bytes the routine read from the file were %r, not 10 20 30 40" % raw)
    if unpacked != bytes([0x11, 0x21, 0x31, 0x41]):
        bad.append("the resource the routine unpacked into the empty handle holds %r, not 11 21 31 41" % unpacked)
    if noload_calls != 0:
        bad.append("the routine ran %d times for a look-up with ResLoad off, not 0" % noload_calls)
    if noload_empty != 1:
        bad.append("the handle got with ResLoad off had a block, not none")
    if load_calls != 1:
        bad.append("the routine ran %d times for LoadResource of an empty handle, not 1" % load_calls)
    if load_b != 0x44:
        bad.append("LoadResource through the default routine left the resource starting with 0x%02x, not 0x44" % load_b)
    if flags != "4000" and seg != 0x53454732:
        bad.append("the routine of the segment that the _LoadSeg got through the vector gave 0x%08x, not 'SEG2'" % seg)
    expected_calls = 5 if flags != "4000" else 4
    if calls != expected_calls:
        bad.append("the routine in the vector ran %d times, not %d (four resources and the segment; the look-up with ResLoad off does not count)" % (
            calls, expected_calls))
if bad:
    print("FAIL: rsrchook1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: rsrchook1")
