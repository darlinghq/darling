#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the callback fixture (callback1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS or FAIL
lines and exits 0 or 1. The model is only named in the messages: with the 68000 and 68010 (24-bit addressing) the control records are in
the record heap below 16 MiB and the checks are the same."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 32:
    bad.append("the result record is %d bytes, not 32 (the application did not reach its end)" % len(data))
else:
    magic, item, calls, dlgeq, seen, alert, note, cval, find, foundeq, track, when, more = struct.unpack(">4sHHHHHHHHHHHI", data[:30])
    if magic != b"CBK1":
        bad.append("bad magic %r" % magic)
    if item != 2:
        bad.append("ModalDialog returned item %d, not 2: the filter procedure's item number did not reach the caller" % item)
    if calls < 3:
        bad.append("the filter procedure of ModalDialog ran %d times, not at least 3 (it answers FALSE twice)" % calls)
    if dlgeq != 1:
        bad.append("the dialog the filter procedure was given is not the one GetNewDialog returned")
    if not seen & 1:
        bad.append("the filter procedure saw no null event (kinds seen: 0x%04x)" % seen)
    if when != 1:
        bad.append("the event record the filter procedure was given had no time stamp: the record did not reach it")
    if alert != 1:
        bad.append("Alert returned %d, not 1 (its filter procedure sets item 1)" % alert)
    if note != 2:
        bad.append("NoteAlert returned %d, not 2 (its filter procedure sets item 2)" % note)
    if cval != 5:
        bad.append("GetControlValue after SetControlValue(5) is %d" % cval)
    if find != 11:
        bad.append("FindControl found part %d, not 11 (inCheckBox)" % find)
    if foundeq != 1:
        bad.append("FindControl did not give the control GetNewControl returned")
    if (cval != 5 or find != 11):
        bad.append("the low word of the ControlHandle GetNewControl returned: 0x%08x" % more)
    if track not in (0, 11):
        bad.append("TrackControl with no mouse button down returned %d, not 0 or 11 (the part under the mouse)" % track)
if bad:
    print("FAIL: callback1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: callback1")
