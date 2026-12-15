#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the sfredraw1 fixture: usage check_result.py RESULT EXIT_STATUS SCREEN0 SCREEN2. RESULT is the record of the application, SCREEN0 the screenshot taken
while the dialog showed the folder it started in and SCREEN2 the one taken after the folder was opened (PNG files). Prints PASS or FAIL
lines and exits 0 or 1; 77 when the image library is missing."""
import struct
import sys

path, rc, shot0, shot2 = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
try:
    from PIL import Image
except ImportError:
    print("SKIP: sfredraw1 (python3 PIL missing)")
    sys.exit(77)


def changed_clusters(png0, png2):
    """the groups of rows of the screen that differ between the two pictures, with 20 or more unchanged rows between two groups"""
    from PIL import ImageChops
    a, b = Image.open(png0).convert("L"), Image.open(png2).convert("L")
    diff = ImageChops.difference(a, b).point(lambda v: 255 if v > 64 else 0)
    rows = []
    width, height = diff.size
    for y in range(height):
        if diff.crop((0, y, width, y + 1)).getbbox() is not None:
            rows.append(y)
    clusters = 0
    last = None
    for y in rows:
        if last is None or y - last >= 20:
            clusters += 1
        last = y
    return clusters


bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 8:
    bad.append("the result record is %d bytes, not 8 (the application did not reach its end)" % len(data))
else:
    magic, state, good = struct.unpack(">4sHH", data)
    if magic != b"SFR1":
        bad.append("bad magic %r" % magic)
    if state < 3:
        bad.append("the filter saw %d null events, so the dialog did not go on to the folder (3 are needed)" % state)
    if good != 0:
        bad.append("reply.good is %d, not 0 (Cancel was pressed)" % good)
try:
    clusters = changed_clusters(shot0, shot2)
except OSError as e:
    bad.append("no screenshot: %s" % e)
else:
    # a dialog that shows another folder changes the folder name above the list and the entries of the list, which are two groups of rows 20 or more apart; with the folder name not drawn again only the list changes
    if clusters < 2:
        bad.append("between the two screenshots only %d group of rows changed: the folder name above the list was not drawn again (or the list was not)" % clusters)
if bad:
    print("FAIL: sfredraw1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sfredraw1")
