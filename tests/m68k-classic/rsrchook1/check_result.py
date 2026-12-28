#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the rsrchook1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG RSRC. RSRC is the resource file of the fixture (the first
long of its header is what the map's first long must be). Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log, rsrc = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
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
if len(data) != 80:
    bad.append("the result record is %d bytes, not 80 (the application did not reach its end)" % len(data))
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
    if seg != 0x53454732:
        bad.append("the routine of the segment that the _LoadSeg got through the vector gave 0x%08x, not 'SEG2'" % seg)
    if calls != 5:
        bad.append("the routine in the vector ran %d times, not 5 (four resources and the segment; the look-up with ResLoad off does not count)" % calls)
# the loads of the Toolbox's own
if len(data) == 80:
    pict, icon, cicn, items, tool_calls, box = struct.unpack(">8s4s8sHH8s", data[36:68])
    for what, got, want in (("the frame of the picture from GetPicture", pict, struct.pack(">4h", 3, 4, 35, 36)),
                            ("the start of the icon from GetIcon", icon, bytes([0x12, 0x34, 0x56, 0x78])),
                            ("the bounds of the icon from GetCIcon", cicn, struct.pack(">4h", 0, 0, 8, 8)),
                            ("the number of items of the menu from GetMenu", items, 3),
                            ("the rectangle of the dialog item", box, struct.pack(">4h", 11, 22, 31, 82)),
                            ):
        if got != want:
            bad.append("%s was %r, not %r" % (what, got, want))
    # one run for each of the six resources at least: a Toolbox function that releases a resource and gets it again loads it again
    if tool_calls < 6:
        bad.append("the routine in the vector ran %d times for the Toolbox's loads, not 6 or more" % tool_calls)
    released, released_err, closed_err, closed = struct.unpack(">LhhL", data[68:])
    for what, got, error in (("released", released, released_err), ("closed the file of", closed, closed_err)):
        if got != 0 or error != -192:
            bad.append("when the routine %s the resource, GetPicture gave 0x%08x with ResError %d, not no handle with -192" % (what, got, error))
if bad:
    print("FAIL: rsrchook1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: rsrchook1")
