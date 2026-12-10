#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the bottleneck procedures fixture (stdprocs1): usage check_result.py RESULT EXIT_STATUS [MODEL]. Prints PASS or
FAIL lines and exits 0 or 1. The model is only named in the messages."""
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
if len(data) != 48:
    bad.append("the result record is %d bytes, not 48 (the application did not reach its end)" % len(data))
else:
    (magic, rectcalls, verbs, top, left, textcalls, count, char, pentext, penline,
     linecalls, stdeq, rnd, after, usercalls, useritem, userdlgeq, gca, gcanil, gcam1, penafter) = struct.unpack(">4s8HL11H", data[:46])
    for ok, msg in (
        (magic == b"SPR1", "bad magic %r" % magic),
        (rectcalls == 3, "the rectangle procedure ran %d times, not 3 (FrameRect, PaintRect, EraseRect)" % rectcalls),
        (verbs == 7, "the rectangle procedure saw the verbs 0x%x, not frame, paint and erase" % verbs),
        ((top, left) == (30, 40), "the rectangle procedure was given the rectangle at (%d, %d), not (30, 40)" % (top, left)),
        (textcalls == 1, "the text procedure ran %d times, not once for DrawString" % textcalls),
        (count == 2, "the text procedure was given byteCount %d, not 2" % count),
        (char == 0x41, "the text procedure was given the character 0x%02x, not 'A'" % char),
        (pentext > 5, "the standard text procedure the custom one called did not move the pen (h = %d)" % pentext),
        (linecalls == 1, "the line procedure ran %d times, not once for LineTo" % linecalls),
        (penline == (30 << 16 | 40), "the pen is at 0x%08x after LineTo(40, 30), not (30, 40): the standard line procedure did not run" % penline),
        (stdeq == 1, "SetStdProcs did not give rectProc the trap address of StdRect"),
        (rnd == 1, "the port's grafProcs did not read back as the record the application stored"),
        (after == 1, "the text procedure ran again with grafProcs NIL (%d calls)" % after),
        (penafter > 5, "DrawString with grafProcs NIL did not draw the standard way (pen h = %d)" % penafter),
        (usercalls >= 1, "DrawDialog and UpdateDialog did not call the user item procedure"),
        (useritem == 1, "the user item procedure was given item %d, not 1" % useritem),
        (userdlgeq == 1, "the user item procedure was not given the dialog GetNewDialog returned"),
        (gca == 1, "GetControlAction did not return the action procedure SetControlAction was given"),
        (gcanil == 1, "GetControlAction did not return NIL after SetControlAction(NIL)"),
        (gcam1 == 1, "GetControlAction did not return -1 after SetControlAction(-1)"),
    ):
        if not ok:
            bad.append(msg)
if bad:
    print("FAIL: stdprocs1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: stdprocs1")
