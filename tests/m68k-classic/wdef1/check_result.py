#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the window definition fixture (wdef1): usage check_result.py WORK windows|screen.
WORK has WDEF.r1 (see code1.s). Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, case = sys.argv[1], sys.argv[2]
bad = []
try:
    data = open(os.path.join(work, "WDEF.r1"), "rb").read()
except OSError:
    data = b""
if len(data) < 26:
    print("FAIL: wdef1 (%s)\n  WDEF.r1 is %d bytes (the application did not get that far)" % (case, len(data)))
    sys.exit(1)
(magic, stage, new_ok, new_count, varcode, new_ptr, dispose_count, storage_ok, storage_ptr, getnew_ok, getnew_count,
 rdoc_ok) = struct.unpack(">4s11H", data[:26])
if magic != b"WDF1" or stage != 6:
    bad.append("bad magic %r or stage %d, not 6 (1: NewWindow with the WDEF, 2: DisposeWindow, 3: in storage, 4: GetNewWindow, 5: rDocProc)"
               % (magic, stage))
if new_ok != 1:
    bad.append("NewWindow(NIL, ..., 128 * 16 + 5) gave NIL: the application's 'WDEF' 128 made no window")
elif (new_count, varcode, new_ptr) != (1, 5, 1):
    bad.append("the definition got wNew %d times (not 1), variation code %d (not 5), the window NewWindow returned: %s"
               % (new_count, varcode, "yes" if new_ptr else "no"))
if new_ok == 1 and dispose_count != 1:
    bad.append("DisposeWindow: the definition got wDispose %d times, not 1" % dispose_count)
if (storage_ok, storage_ptr) != (1, 1):
    bad.append("NewWindow(storage, ..., 128 * 16 + 2): the window is the storage: %s; wNew got the storage: %s"
               % ("yes" if storage_ok else "no", "yes" if storage_ptr else "no"))
if (getnew_ok, getnew_count) != (1, 1):
    bad.append("GetNewWindow(128) with 'WIND' 128 naming the definition: a window: %s, wNew %d times (not 1)"
               % ("yes" if getnew_ok else "no", getnew_count))
if rdoc_ok != 1:
    bad.append("NewWindow(NIL, ..., rDocProc) gave NIL")
if bad:
    print("FAIL: wdef1 (%s)" % case)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: wdef1 (%s)" % case)
