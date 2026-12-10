#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result of the system font fixture (sysfont1): usage check_result.py SYSF1.m1 SystemFont.r EXIT_STATUS.
The record (sysfont1.inc) is followed by the screen's pixels (1 bit per pixel, the classic screen). The titles File and Edit of the
menu bar must be the glyphs of the 'NFNT' of family 0 in SystemFont.r, read here with a reader of its own (Inside Macintosh: Text,
"The Bitmapped Font ('NFNT') Resource"): each title's text, the columns of its advances and the rows of its font rectangle, must
appear in the menu bar exactly, ink black and the rest white. Prints PASS or FAIL lines and exits 0 or 1."""
import re
import struct
import sys

path, font_path, rc = sys.argv[1], sys.argv[2], int(sys.argv[3])
bad = []


def resources(text):
    found = {}
    for m in re.finditer(r"data '(....)' \((-?\d+), \"([^\"]*)\"\) \{(.*?)\};", text, re.S):
        data = bytes.fromhex("".join(re.findall(r'\$"([0-9A-F ]*)"', m.group(4))).replace(" ", ""))
        found[(m.group(1), int(m.group(2)))] = (m.group(3), data)
    return found


res = resources(open(font_path).read())
family_name, fond = res[("FOND", 0)]
nfnt_id = struct.unpack(">h", fond[58:60])[0]
d = res[("NFNT", nfnt_id)][1]
(font_type, first, last, wid_max, kern_max, n_descent, rect_w, rect_h, ow_loc, ascent, descent, leading,
 row_words) = struct.unpack(">13h", d[:26])
count = last - first + 3
loc = struct.unpack(">%dH" % count, d[26 + 2 * row_words * rect_h:26 + 2 * row_words * rect_h + 2 * count])
ow = struct.unpack(">%dH" % count, d[16 + 2 * ow_loc:16 + 2 * ow_loc + 2 * count])


def glyph(c):
    i = c - first if first <= c <= last and ow[c - first] != 0xFFFF else last - first + 1
    return i, ow[i] & 0xFF, (ow[i] >> 8) + kern_max


def text_picture(text):
    """{(x, y): ink} over the advances of the text and the font rectangle, y from 0 (the ascent line)"""
    pic, pen = {}, 0
    for ch in text.encode("mac_roman"):
        i, advance, offset = glyph(ch)
        for y in range(rect_h):
            for x in range(advance):
                pic.setdefault((pen + x, y), False)
            for x in range(loc[i], loc[i + 1]):
                if d[26 + y * row_words * 2 + x // 8] & (0x80 >> (x % 8)):
                    pic[(pen + offset + x - loc[i], y)] = True
        pen += advance
    return pic, pen


def width_of(text):
    return text_picture(text)[1]


if rc != 0:
    bad.append("the launcher exited with status %d" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) < 68:
    bad.append("the record is %d bytes, not 68 and the screen (the application did not reach its end)" % len(data))
else:
    magic, stage = struct.unpack(">4sH", data[:6])
    base, row_bytes, top, left, bottom, right = struct.unpack(">IH4h", data[6:20])
    mbar, sysfam, fnum = struct.unpack(">Hhh", data[20:26])
    info = struct.unpack(">4h", data[26:34])
    width = struct.unpack(">h", data[34:36])[0]
    name = data[37:37 + data[36]].decode("mac_roman") if data[36] <= 31 else None
    row_bytes &= 0x3FFF
    screen = data[68:]

    def expect(what, got, want):
        if got != want:
            bad.append("%s is %r, not %r" % (what, got, want))

    expect("the magic", magic, b"SYF1")
    expect("the last stage reached", stage, 4)
    expect("MBarHeight", mbar, 20)
    expect("SysFontFam (the system font is family 0)", sysfam, 0)
    expect("GetFontName(0) (the name of 'FOND' 0)", name, family_name)
    expect("GetFNum of that name", fnum, 0)
    expect("GetFontInfo of TextFont(0), TextSize(12): ascent, descent, widMax, leading", info, (ascent, descent, wid_max, leading))
    expect("StringWidth(\"File\")", width, width_of("File"))
    height = bottom - top
    if len(screen) != row_bytes * height or (right - left) > row_bytes * 8:
        bad.append("the screen is %d bytes, not %d rows of %d bytes" % (len(screen), height, row_bytes))
    else:
        def black(x, y):
            return bool(screen[y * row_bytes + x // 8] & (0x80 >> (x % 8)))

        for title in ("File", "Edit"):
            pic, advance = text_picture(title)
            hits = [(x0, y0) for y0 in range(0, mbar - rect_h + 1) for x0 in range(0, right - left - advance)
                    if all(black(x0 + x, y0 + y) == ink for (x, y), ink in pic.items())]
            if len(hits) != 1:
                bad.append("the title %s in the bitmap system font appears %d times in the menu bar, not once" % (title, len(hits)))
if bad:
    print("FAIL: sysfont1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: sysfont1")
