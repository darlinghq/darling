#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks a run of the screen depth fixture scrdepth1: usage check_result.py RESULT LOG CASE DEPTH LINE EXIT_STATUS WIDTH HEIGHT.
The main screen has DEPTH bits per pixel before and after InitGraf and after the event loop; qd.screenBits, ScrnBase and ScreenRow describe the main device's
pixel map; the launcher's output has one line about the depth, with the reason that LINE names (bw: black and white for no colour resources (a SIZE
resource does not count); ppat, pict2: 256 colours for that reason; set, set-app: the setting for every program or for this one decided).
Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, log, case, want, line, rc = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), sys.argv[5], int(sys.argv[6])
want_w, want_h = int(sys.argv[7]), int(sys.argv[8])
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
try:
    text = open(log, "r", errors="replace").read()
except OSError:
    text = ""
if len(data) != 36:
    bad.append("the result record is %d bytes, not 36 (the application did not reach its end; exit status %d)" % (len(data), rc))
else:
    magic, stage, depth, pm_base, pm_row, sb_row, sb_base, scrnbase, screenrow, later, right, bottom, early = struct.unpack(">4sHHIHHIIHHHHHxx", data)
    if magic != b"SDP1":
        bad.append("bad magic %r" % magic)
    if stage != 3:
        bad.append("the application stopped at step %d of 3" % stage)
    if early != want:
        bad.append("the main screen has %d bits per pixel before InitGraf, not %d" % (early, want))
    if depth != want:
        bad.append("the main screen has %d bits per pixel after InitGraf, not %d" % (depth, want))
    if later != want:
        bad.append("the main screen has %d bits per pixel after the event loop, not %d" % (later, want))
    if pm_base == 0:
        bad.append("the main device's pixel map has no base address")
    if sb_base != pm_base or scrnbase != pm_base:
        bad.append("qd.screenBits.baseAddr 0x%08x and ScrnBase 0x%08x are not the pixel map's base address 0x%08x" % (sb_base, scrnbase, pm_base))
    if sb_row != pm_row or screenrow != pm_row:
        bad.append("qd.screenBits.rowBytes %d and ScreenRow %d are not the pixel map's row size %d" % (sb_row, screenrow, pm_row))
    if (right, bottom) != (want_w, want_h):
        bad.append("qd.screenBits.bounds is %dx%d, not %dx%d (classic_screen.h, GUESS S2)" % (right, bottom, want_w, want_h))
    if right > 0 and pm_row * 8 < right * want:
        bad.append("the row size %d is too small for %d pixels of %d bits" % (pm_row, right, want))
notes = [l for l in text.splitlines() if l.startswith("classic: \"scrdepth1\"")]
expect = {
    "bw": "black-and-white screen because it has no colour resources",
    "ppat": "256-colour screen because it has colour resources (ppat)",
    "pict2": "256-colour screen because it has colour resources (version 2 PICT)",
    "set": "because the setting ClassicScreenDepth for every program says so (Automatic would give ",
    "set-app": "because the setting ClassicScreenDepth.SDP1 for this program says so (Automatic would give ",
}
if len(notes) != 1:
    bad.append("the launcher printed %d lines about the screen's depth, not one" % len(notes))
elif expect[line] not in notes[0] or ("gets a %dx%d" % (want_w, want_h) not in notes[0] and "%dx%d (as set)" % (want_w, want_h) not in notes[0]) or "System Settings > Darling > Classic" not in notes[0]:
    bad.append("the line about the screen's depth does not say %r: %r" % (expect[line], notes[0]))
if bad:
    print("FAIL: scrdepth1 %s" % case)
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: scrdepth1 %s" % case)
