#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the bitmap font fixture (font1): usage check_result.py RESULT EXIT_STATUS.
Prints PASS or FAIL lines and exits 0 or 1."""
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
if len(data) != 40:
    bad.append("the result record is %d bytes, not 40 (the application did not reach its end)" % len(data))
else:
    (magic, stage, penafter, glypha, glyphc, strwidth, charwidth, ascent, descent, widmax, leading, missing, penmiss, copy,
     textwidth) = struct.unpack(">4sHHIIHHHHHHIHHH", data[:38])
    if magic != b"FNT1":
        bad.append("bad magic %r" % magic)

    def expect(name, got, want):
        if got != want:
            bad.append("%s is %s, not %s" % (name, got if got < 16 else hex(got), want if want < 16 else hex(want)))

    # the font of the application's own FONT resource, glyphs of 3 pixels: A is .#. #.# ### #.#
    expect("the 12 pixels of A drawn with the application's FONT resource", glypha, 0x57D)
    expect("the pen after A (advance 4 from 20)", penafter, 24)
    # C is 2 wide, offset by 1 pixel from its origin: ## #. #. ## at h = 25, and the pixel at its origin white
    expect("the pixels of C (image offset by one pixel, nothing at the origin)", glyphc, 0xEB)
    expect("StringWidth of ABC (4 + 4 + 3)", strwidth, 11)
    expect("CharWidth of C", charwidth, 3)
    expect("TextWidth of CAB", textwidth, 11)
    expect("GetFontInfo ascent", ascent, 3)
    expect("GetFontInfo descent", descent, 1)
    expect("GetFontInfo widMax", widmax, 4)
    expect("GetFontInfo leading", leading, 1)
    expect("the missing glyph drawn for a character the font does not have", missing, 0xF6F)
    expect("the pen after the missing glyph (advance 4 from 60)", penmiss, 64)
    expect("srcCopy over black: the glyph's background white at (41,27), its ink black at (42,27)", copy, 1)
if bad:
    print("FAIL: font1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: font1")
