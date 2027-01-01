#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the dlgrec1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

# the field, the value it must have, and what a wrong value means
FIELDS = [
    ("own", 1, "NewWindow did not give the program's storage back"),
    ("label", 1, "UpdateDialog drew nothing in the static text's rectangle"),
    ("edit", 1, "UpdateDialog drew nothing in the edit text's rectangle"),
    ("calls", 1, "UpdateDialog did not call the user item's procedure once"),
    ("useritem", 3, "the user item's procedure got another item number"),
    ("userwin", 1, "the user item's procedure got another window"),
    ("got1", 1, "GetDialogItem did not give the static text's handle"),
    ("got3", 1, "GetDialogItem did not give the user item's procedure"),
    ("badcount", 0, "a list that says more items than its handle holds was taken"),
    ("short", 0, "a block that holds a WindowRecord only was taken for a dialog record"),
    ("done", 1, "the program did not reach its end"),
    ("otherkind", 0, "DialogSelect took the events of a window whose kind is negative (a desk accessory's)"),
    ("typed", 2, "DialogSelect did not report the edit text item for a key"),
    ("length", 7, "a typed character is not in the edit text item's handle"),
    ("field", 1, "editField of the record is no longer the edit text item"),
    ("clicked", 3, "DialogSelect did not report the user item for a click in it"),
    ("ptrsize", 156, "SetPtrSize did not shrink the storage (the check of a WindowRecord only needs that)"),
    ("after", 1, "the item behind the user item was not drawn after the user item's own Dialog Manager calls"),
    ("ctrl", 1, "GetDialogItem did not give the button's control"),
    ("found", 3, "FindDialogItem did not find the button"),
    ("gone", 1, "the program did not get past the user item that closed its window"),
    ("selfield", 1, "SelectDialogItemText did not give the record to the edit text item"),
    ("sellength", 1, "a key did not replace the text that SelectDialogItemText selected"),
    ("hidden", 16394, "HideDialogItem did not move the item's rectangle in the list"),
    ("shown", 10, "ShowDialogItem did not move the item's rectangle back"),
    ("setrect", 12, "SetDialogItem did not store the rectangle in the list"),
    ("setproc", 1, "SetDialogItem did not store the user item's procedure in the list"),
    ("setkind", 136, "GetDialogItem did not give the type and handle that SetDialogItem stored for another kind"),
    ("isdialog", 0, "IsDialogEvent took an event of a window whose kind is not dialogKind"),
    ("ownkind", 2, "DialogSelect did not type into a program's own dialog record whose window kind is the program's"),
    ("plain", 0, "DialogSelect took the events of a plain window of the program's own kind"),
]

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
size = 4 * (len(FIELDS) + 1)
if len(data) != size:
    bad.append("the result record is %d bytes, not %d (the application did not reach its end)" % (len(data), size))
elif data[:4] != b"DLR1":
    bad.append("bad magic %r" % data[:4])
else:
    for (name, want, meaning), got in zip(FIELDS, struct.unpack(">%dL" % len(FIELDS), data[4:])):
        if got != want:
            bad.append("%s (%s is %d, not %d)" % (meaning, name, got, want))
if bad:
    print("FAIL: dlgrec1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: dlgrec1")
