#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the dialog storage fixture (dlgstore1): usage check_result.py WORK MODEL. WORK has DSTO.r1 (see code1.s).
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, model = sys.argv[1], sys.argv[2]
try:
    data = open(os.path.join(work, "DSTO.r1"), "rb").read()
except OSError:
    data = b""
if len(data) < 50:
    print("FAIL: dlgstore1 (%s)\n  DSTO.r1 is %d bytes (the application did not get that far)" % (model, len(data)))
    sys.exit(1)
(magic, stage, kind, storage, dialog, ref_con, text, front, window_list, written, item, after, closed,
 default) = struct.unpack(">4sHHIIIIIIIIIIH", data[:50])
bad = []
if magic != b"DST1" or stage != 5:
    bad.append("bad magic %r or stage %d, not 5" % (magic, stage))
for what, got, wanted in (
        ("GetNewDialog", dialog, storage),
        ("windowKind in the storage", kind, 2),
        ("refCon in the storage", ref_con, 0x78),
        ("aDefItem in the storage", default, 1),
        ("FrontWindow", front, storage),
        ("WindowList", window_list, storage),
        ("GetWRefCon after a store into the storage", written, 0x0BADCAFE),
        ("the dialog of the user item procedure", item, storage),
        ("refCon in the storage after CloseDialog", after, 0x0BADCAFE),
        ("FrontWindow after CloseDialog", closed, 0)):
    if got != wanted:
        bad.append("%s is 0x%08x, not 0x%08x" % (what, got, wanted))
if not text:
    bad.append("textH in the storage is NIL")
if bad:
    print("FAIL: dlgstore1 (%s)" % model)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: dlgstore1 (%s)" % model)
