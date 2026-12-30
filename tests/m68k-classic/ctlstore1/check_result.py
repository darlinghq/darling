#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the control storage fixture (ctlstore1): usage check_result.py WORK MODEL. WORK has CSTO.r1 (see code1.s).
Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

work, model = sys.argv[1], sys.argv[2]
try:
    data = open(os.path.join(work, "CSTO.r1"), "rb").read()
except OSError:
    data = b""
if len(data) != 86:
    print("FAIL: ctlstore1 (%s)\n  CSTO.r1 is %d bytes (the application did not get that far)" % (model, len(data)))
    sys.exit(1)
(magic, stage, chain, window, dialog, owner1, owner2, hidden, part, in_port, dialog_port, item, control, dialog_list, dialog_owner,
 hit, updates) = struct.unpack(">4sHHIIIIHHIIIIIIHH", data[:56])
updated = struct.unpack(">4I", data[56:72])[:updates]
event, message, closed, disposed = struct.unpack(">HIiI", data[72:86])
bad = []
if magic != b"CST1" or stage != 8:
    bad.append("bad magic %r or stage %d, not 8" % (magic, stage))
for what, got, wanted in (
        ("the chain of controlList and nextControl", chain, 1),
        ("contrlOwner of the first control", owner1, window),
        ("contrlOwner of the second control", owner2, window),
        ("the part of a control whose contrlVis was cleared", hidden, 0),
        ("the part of the control shown again at its new contrlRect", part, 11),
        ("inPort of an edit record", in_port, window),
        ("inPort of the dialog's edit record", dialog_port, dialog),
        ("the handle in the item list", item, control),
        ("controlList of the dialog", dialog_list, control),
        ("contrlOwner of the dialog's control", dialog_owner, dialog),
        ("the item of ModalDialog", hit, 9),
        ("the event after the dialog", event, 6),
        ("the message of the event after the dialog", message, window),
        ("the size of the block after CloseWindow", closed, 156),
        ("the size of the block after DisposWindow (memWZErr)", disposed, (-111) & 0xFFFFFFFF)):
    if got != wanted:
        bad.append("%s is 0x%08x, not 0x%08x" % (what, got, wanted))
for what, wanted in (("window behind", window), ("dialog", dialog)):
    if wanted not in updated:
        bad.append("the filter function got no update event of the %s (messages: %s)" % (what, " ".join("0x%08x" % m for m in updated)))
if not control:
    bad.append("the dialog's button has no handle")
if bad:
    print("FAIL: ctlstore1 (%s)" % model)
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: ctlstore1 (%s)" % model)
