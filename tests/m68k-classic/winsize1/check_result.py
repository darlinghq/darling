#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the windowed screen size fixture (winsize1): usage check_result.py RESULT WINDOWS BACKEND SCREEN HOST.
WINDOWS has the title, size (WxH), and on X11 the absolute position (X and Y) of each window of the window system, separated by tabs;
SCREEN is the size (WxH) the main screen must have seen, HOST the size of the host display. The screen's bounds, the main device's rectangle
and pixel map, ScreenRow and ScrnBase must all describe a screen of that size at (0, 0); the window made 20 points in from the lower right of the
bounds must be at those global coordinates and a window of the window system of its size, and on X11 at the place of the screen on the host
display (centred) plus its place in the screen. Prints PASS or FAIL lines and exits 0 or 1."""
import struct
import sys

path, windows, backend, screen, host = sys.argv[1:6]
RECORD = 64
bad = []
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != RECORD:
    print("FAIL: winsize1\n  the result record is %d bytes, not %d (the application did not reach its end)" % (len(data), RECORD))
    sys.exit(1)
magic, stage = struct.unpack(">4sH", data[:6])
base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", data[8:22])
screen_row, scrn_base = struct.unpack(">HI", data[22:28])
gd = struct.unpack(">4h", data[28:36])
pm_row, pm_base = struct.unpack(">HI", data[36:42])
pm_bounds = struct.unpack(">4h", data[42:50])
win = struct.unpack(">4h", data[50:58])
gv, gh = struct.unpack(">2h", data[58:62])
row_bytes &= 0x3FFF
width, height = right - left, bottom - top
want_w, want_h = (int(v) for v in screen.split("x"))
if magic != b"WSZ1" or stage != 4:
    bad.append("bad magic %r or stage %d" % (magic, stage))
if (top, left) != (0, 0) or (width, height) != (want_w, want_h):
    bad.append("screenBits.bounds is %dx%d at (%d, %d), not %s at (0, 0)" % (width, height, left, top, screen))
if gd != (0, 0, want_h, want_w):
    bad.append("the main device's gdRect is %s, not (0, 0, %d, %d)" % (gd, want_h, want_w))
if pm_bounds != (0, 0, want_h, want_w):
    bad.append("the main device's pixel map bounds are %s, not (0, 0, %d, %d)" % (pm_bounds, want_h, want_w))
if row_bytes == 0 or row_bytes * 8 < width:
    bad.append("screenBits.rowBytes is %d, too small for %d pixels" % (row_bytes, width))
if screen_row != row_bytes or pm_row != row_bytes:
    bad.append("ScreenRow is %d and the device's rowBytes %d, screenBits.rowBytes is %d" % (screen_row, pm_row, row_bytes))
if scrn_base != base or pm_base != base or base == 0:
    bad.append("ScrnBase is %#x and the device's baseAddr %#x, screenBits.baseAddr is %#x" % (scrn_base, pm_base, base))
if win != (bottom - 120, right - 240, bottom - 20, right - 20):
    bad.append("the window was made at %s, not 20 in from the corner of the bounds" % (win,))
if (gv, gh) != (win[0], win[1]):
    bad.append("LocalToGlobal(0, 0) in the window is (%d, %d), not its top left (%d, %d)" % (gv, gh, win[0], win[1]))
try:
    lines = [l.split("\t") for l in open(windows).read().splitlines() if l.strip()]
except OSError:
    lines = []
mine = [l for l in lines if l[0].strip() == "winsize"]
if not mine:
    bad.append("the window is not a window of the window system (found %r)" % [l[0] for l in lines])
else:
    entry = mine[0]
    if entry[1].strip() != "220x100":
        bad.append("the window of the window system is %s, not 220x100" % entry[1].strip())
    if backend != "wayland" and host:
        hw, hh = (int(v) for v in host.split("x"))
        x, y = int(entry[2]), int(entry[3])
        # centred on the host display; a menu strip of 22 points can be above the content
        ex, ey = (hw - want_w) // 2 + left + win[1], (hh - want_h) // 2 + top + win[0]
        if x != ex or not ey - 22 <= y <= ey:
            bad.append("the window is at (%d, %d) on the host display, not at (%d, %d): the screen centred plus the window's place" % (x, y, ex, ey))
        if not (0 <= x and x + 220 <= hw and 0 <= y and y + 100 <= hh):
            bad.append("the window is not on the host display (%dx%d)" % (hw, hh))
if bad:
    print("FAIL: winsize1")
    for line in bad[:20]:
        print("  " + line)
    sys.exit(1)
print("PASS: winsize1 (%s)" % screen)
