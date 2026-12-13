#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the cdef1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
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
if len(data) != 84:
    bad.append("the result record is %d bytes, not 84 (the application did not reach its end: NewControl gave no control?)" % len(data))
else:
    (magic, ctl, deref, top, left, bottom, right, vis, hilite, value, vmin, vmax, refcon, title, found_in, found_out, tested,
     new_value, data_mark, window, init, var_code, draws, draw_hilite, draw_value, tests, disposes, _pad, port, point,
     after_value) = struct.unpack(">4sLL4hBBhhhL8sHHHHLL" + "HHHHHHHHLL" + "H", data[:82])
    if magic != b"CDF1":
        bad.append("bad magic %r" % magic)
    if ctl == 0:
        bad.append("NewControl with the definition ID of the application's 'CDEF' 128 gave no control")
    if deref == 0:
        bad.append("the control is not a handle: the master pointer is 0")
    if (top, left, bottom, right) != (10, 10, 40, 90):
        bad.append("contrlRect is (%d, %d, %d, %d), not (10, 10, 40, 90)" % (top, left, bottom, right))
    if vis == 0:
        bad.append("contrlVis is 0 for a control made visible")
    if hilite != 0:
        bad.append("contrlHilite is %d, not 0" % hilite)
    if (value, vmin, vmax) != (7, 3, 9):
        bad.append("contrlValue, contrlMin and contrlMax are %d, %d, %d, not 7, 3, 9" % (value, vmin, vmax))
    if refcon == 0:
        bad.append("contrlRfCon is 0")
    if title[:3] != b"\x02Cd\x00"[:3]:
        bad.append("contrlTitle is %r, not the Pascal string 'Cd'" % title[:3])
    if found_in != 5:
        bad.append("FindControl in the control gave part %d, not the 5 that testCntl answers" % found_in)
    if found_out != 0:
        bad.append("FindControl outside the control gave part %d, not 0" % found_out)
    if tested != 5:
        bad.append("TestControl gave part %d, not 5" % tested)
    if new_value != 8 or after_value != 8:
        bad.append("after SetControlValue(8) GetControlValue gave %d and contrlValue is %d, not 8" % (new_value, after_value))
    if data_mark != 0x00ABC124:
        bad.append("contrlData is 0x%08x: what initCntl stored into the record is not there (0x00ABC124)" % data_mark)
    if init != 1:
        bad.append("the definition function got %d initCntl messages, not 1" % init)
    if var_code != 3:
        bad.append("the variation code is %d, not 3" % var_code)
    if draws < 3:
        bad.append("the definition function got %d drawCntl messages, not at least 3 (NewControl, SetControlValue, HiliteControl)" % draws)
    if draw_hilite != 5:
        bad.append("contrlHilite at the last drawCntl is %d, not the 5 of HiliteControl" % draw_hilite)
    if draw_value != 8:
        bad.append("contrlValue at the last drawCntl is %d, not 8" % draw_value)
    if tests < 2:
        bad.append("the definition function got %d testCntl messages, not at least 2" % tests)
    if point != 0x00140032:
        bad.append("the parameter of the last testCntl is 0x%08x, not the point (v 20, h 50)" % point)
    if disposes != 1:
        bad.append("the definition function got %d dispCntl messages, not 1" % disposes)
    if window == 0 or port != window:
        bad.append("thePort during drawCntl is 0x%08x, not the port of the control's window, 0x%08x" % (port, window))
if bad:
    print("FAIL: cdef1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: cdef1")
