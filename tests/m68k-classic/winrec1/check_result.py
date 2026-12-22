#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the window record fixture (winrec1): usage check_result.py WORK MODEL. WORK has WREC.r1 (see code1.s).
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, model = sys.argv[1], sys.argv[2]
try:
    data = open(os.path.join(work, "WREC.r1"), "rb").read()
except OSError:
    data = b""
if len(data) < 44:
    print("FAIL: winrec1 (%s)\n  WREC.r1 is %d bytes (the application did not get that far)" % (model, len(data)))
    sys.exit(1)
(magic, stage, stack_ok, field, wdef0, hit, stored, ref_con, template, rounded, wdef1, variant,
 variant_stack) = struct.unpack(">4sHHIIIIIIIIHH", data[:44])
bad = []
# with 24-bit addressing (68000, 68010) the variation code is in the high byte of the field
narrow = model in ("68000", "68010")


def expect(value, handle, variant):
    return ((handle & 0xFFFFFF) | (variant << 24)) if narrow else handle


if magic != b"WRC1" or stage != 6:
    bad.append("bad magic %r or stage %d, not 6" % (magic, stage))
if not wdef0 or not wdef1:
    bad.append("GetResource('WDEF', 0) gave 0x%08x and ('WDEF', 1) 0x%08x" % (wdef0, wdef1))
if not field or field != expect(field, wdef0, 4):
    bad.append("windowDefProc of a window in storage (procID 4) is 0x%08x, 'WDEF' 0 is 0x%08x" % (field, wdef0))
if (stack_ok, hit) != (1, 0):
    bad.append("the definition called with wHit: parameters popped %d, result 0x%08x (not 0)" % (stack_ok, hit))
if (variant, variant_stack) != (4, 1):
    bad.append("GetWVariant of the window (procID 4) gave %d (not 4), parameter popped %d" % (variant, variant_stack))
if (stored, ref_con) != (0x00012345, 7):
    bad.append("after storing 0x00012345 in windowDefProc and SetWRefCon(7): the field is 0x%08x, the refCon %d" % (stored, ref_con))
if not template or template != expect(template, wdef0, 8):
    bad.append("windowDefProc of GetNewWindow (procID 8) is 0x%08x, 'WDEF' 0 is 0x%08x" % (template, wdef0))
if not rounded or rounded != expect(rounded, wdef1, 0):
    bad.append("windowDefProc of rDocProc is 0x%08x, 'WDEF' 1 is 0x%08x" % (rounded, wdef1))
if bad:
    print("FAIL: winrec1 (%s)" % model)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: winrec1 (%s)" % model)
