#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Tests bdf_to_nfnt.py: converts small BDF fonts written here and reads the 'NFNT' and 'FOND' back with a reader of its own,
written from Inside Macintosh: Text ("The Bitmapped Font ('NFNT') Resource", "The Font Family ('FOND') Resource").

usage: bdf_to_nfnt_test.py PATH/TO/bdf_to_nfnt.py [PATH/TO/SystemFont.r]

With SystemFont.r, also checks the font that ClassicSystem.rsrc ships: family 0, 12 points, the Menu Manager's marks, and no
glyph at $F0.
"""
import importlib.util
import os
import re
import struct
import sys
import tempfile
import unittest

CONVERTER = None
SHIPPED = None

# Darling's logo glyph: SystemFontSymbols.bdf, U+E800, which the system font has at $14 and $F0
LOGO = ["....###....",
        "...#####...",
        ".#########.",
        ".#.......#.",
        ".#.#####.#.",
        ".#.#####.#.",
        ".#.#####.#.",
        ".#.......#.",
        ".#.......#.",
        "###########",
        "###.....###"]


def load_converter():
    spec = importlib.util.spec_from_file_location("bdf_to_nfnt", CONVERTER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def bdf(glyphs, ascent=8, descent=2, default=None, extra=""):
    """A BDF font: glyphs = {code: (advance, xoff, yoff, ["#.." rows, top first])}"""
    out = ["STARTFONT 2.1", "FONT test", "SIZE 10 75 75", "FONTBOUNDINGBOX 8 10 0 -2", "STARTPROPERTIES 3",
           "FONT_ASCENT %d" % ascent, "FONT_DESCENT %d" % descent]
    out.append("DEFAULT_CHAR %d" % default if default is not None else "COMMENT no default")
    out += ["ENDPROPERTIES", "CHARS %d" % len(glyphs)]
    for code, (advance, xoff, yoff, rows) in glyphs.items():
        w = max([len(r) for r in rows] or [0])
        out += ["STARTCHAR c%d" % code, "ENCODING %d" % code, "DWIDTH %d 0" % advance,
                "BBX %d %d %d %d" % (w, len(rows), xoff, yoff), "BITMAP"]
        for r in rows:
            bits = r.replace(".", "0").replace("#", "1").ljust((w + 7) // 8 * 8, "0")
            out.append("%0*X" % (len(bits) // 4, int(bits, 2)))
        out.append("ENDCHAR")
    return "\n".join(out) + "\nENDFONT\n" + extra


def resources(r_text):
    """{(type, id): (name, bytes)} of the data statements of a .r file"""
    found = {}
    for m in re.finditer(r"data '(....)' \((-?\d+), \"([^\"]*)\"\) \{(.*?)\};", r_text, re.S):
        data = bytes.fromhex("".join(re.findall(r'\$"([0-9A-F ]*)"', m.group(4))).replace(" ", ""))
        found[(m.group(1), int(m.group(2)))] = (m.group(3), data)
    return found


class Font:
    """The 'NFNT' record, read with the field order of IM Text (13 integers, then the strike and the two tables)"""

    def __init__(self, data):
        (self.fontType, self.firstChar, self.lastChar, self.widMax, self.kernMax, self.nDescent, self.fRectWidth,
         self.fRectHeight, self.owTLoc, self.ascent, self.descent, self.leading, self.rowWords) = struct.unpack(">13h", data[:26])
        self.data = data
        n = self.lastChar - self.firstChar + 3
        strike_end = 26 + self.rowWords * 2 * self.fRectHeight
        self.loc = struct.unpack(">%dH" % n, data[strike_end:strike_end + 2 * n])
        ow_at = 16 + 2 * self.owTLoc
        self.ow = struct.unpack(">%dH" % n, data[ow_at:ow_at + 2 * n])
        self.length_ok = ow_at + 2 * n == len(data)

    def index(self, code):
        i = code - self.firstChar
        if i < 0 or code > self.lastChar or self.ow[i] == 0xFFFF:
            return self.lastChar - self.firstChar + 1
        return i

    def advance(self, code):
        return self.ow[self.index(code)] & 0xFF

    def picture(self, code):
        """The glyph's pixels as rows of '#' and '.', from the ascent line down, columns from the origin + kernMax"""
        i = self.index(code)
        left, right = self.loc[i], self.loc[i + 1]
        offset = self.ow[i] >> 8
        rows = []
        for y in range(self.fRectHeight):
            row = ["."] * (offset + right - left)
            for x in range(left, right):
                byte = self.data[26 + y * self.rowWords * 2 + x // 8]
                if byte & (0x80 >> (x % 8)):
                    row[offset + x - left] = "#"
            rows.append("".join(row).rstrip("."))
        return rows


class ConverterTest(unittest.TestCase):
    def convert(self, fonts, *options):
        conv = load_converter()
        with tempfile.TemporaryDirectory() as d:
            paths = []
            for i, text in enumerate(fonts):
                p = os.path.join(d, "f%d.bdf" % i)
                with open(p, "w") as f:
                    f.write(text)
                paths.append(p)
            out = os.path.join(d, "out.r")
            rc = conv.main(list(options) + [out] + paths)
            if rc:
                return rc, None
            with open(out) as f:
                return rc, f.read()

    def test_glyphs_metrics_and_tables(self):
        a = ["..#..", ".#.#.", "#...#", "#####", "#...#"]
        g = ["####", "#...", "#.##", "#..#", "####", "...#", "###."]   # descends 2 below the baseline
        j = ["..#", "...", "..#", "..#", "#.#", ".#."]                   # kerns one pixel to the left
        box = ["###", "#.#", "###"]
        main = bdf({0x41: (6, 0, 0, a), 0x67: (5, 0, -2, g), 0x6A: (3, -1, -2, j), 0xFFFE: (4, 0, 0, box)}, default=0xFFFE)
        rc, text = self.convert([main], "--family", "100", "--name", "Test Face", "--size", "10")
        self.assertEqual(rc, 0)
        res = resources(text)
        name, nfnt = res[("NFNT", 128 * 100 + 10)]
        self.assertEqual(name, "Test Face 10")
        f = Font(nfnt)
        self.assertTrue(f.length_ok)
        self.assertEqual((f.firstChar, f.lastChar), (0x41, 0x6A))
        self.assertEqual((f.ascent, f.descent, f.leading, f.fRectHeight, f.nDescent), (8, 2, 0, 10, -2))
        self.assertEqual(f.kernMax, -1)
        self.assertEqual(f.widMax, 6)
        self.assertEqual(f.fRectWidth, 6)          # 'A' from 0 to 5, 'j' from -1: 5 - (-1)
        self.assertEqual((f.fontType >> 2) & 3, 0)  # 1 bit deep
        self.assertEqual(f.fontType & 3, 0)         # no optional tables
        self.assertEqual(f.ow[-1], 0xFFFF)
        self.assertEqual(f.loc[-1], 5 + 4 + 3 + 3)  # the strike ends after the last image
        self.assertEqual(f.rowWords, 1)
        # 'A': rows 3 to 7 (the baseline is below row 7), one column right of the kernMax origin
        pa = f.picture(0x41)
        self.assertEqual(pa[3:8], ["." + r.rstrip(".") for r in a])
        self.assertEqual(pa[:3] + pa[8:], [""] * 5)
        self.assertEqual(f.advance(0x41), 6)
        # 'g' reaches the last row; 'j' starts in the kernMax column
        self.assertEqual(f.picture(0x67)[3:], ["." + r.rstrip(".") for r in g])
        self.assertEqual(f.picture(0x6A)[4:], [r.rstrip(".") for r in j])
        self.assertEqual(f.advance(0x6A), 3)
        # characters between them and outside are the missing glyph (DEFAULT_CHAR)
        self.assertEqual(f.ow[0x42 - 0x41], 0xFFFF)
        self.assertEqual(f.loc[0x42 - 0x41], f.loc[0x43 - 0x41])
        self.assertEqual(f.picture(0x42)[5:8], ["." + r for r in box])
        self.assertEqual(f.advance(0x20), 4)
        # the family: ID, the association table, and 1-point metrics in 4.12 fixed point
        fname, fond = res[("FOND", 100)]
        self.assertEqual(fname, "Test Face")
        fam = struct.unpack(">HhhhHHHH", fond[:16])
        self.assertEqual(fam[1:4], (100, 0x41, 0x6A))
        self.assertEqual(fam[4], round(8 / 10 * 4096))
        self.assertEqual(fam[5], round(2 / 10 * 4096))
        self.assertEqual(fam[7], round(6 / 10 * 4096))
        self.assertEqual(struct.unpack(">hhhh", fond[52:]), (0, 10, 0, 128 * 100 + 10))
        self.assertEqual(len(fond), 60)

    def test_marks_fallback_and_no_apple_logo(self):
        # $14 (kAppleLogoCharCode) and $F0 (the Apple logo's place in Mac OS Roman) take Darling's own logo, U+E800 of a BDF; U+F8FF, the
        # Apple logo of other fonts, is never taken
        dot = ["#"]
        main = bdf({0x2318: (7, 0, 0, ["#.#", ".#.", "#.#"]), 0xF8FF: (8, 0, 0, ["####"] * 4), 0xC4: (6, 0, 0, dot),
                    0: (3, 0, 0, dot)}, default=0)
        more = bdf({0x2713: (8, 0, 0, ["..#", "##."]), 0x2318: (9, 0, 0, dot), 0xC4: (2, 0, 0, dot),
                    0xE800: (10, 1, 0, ["#.#", ".#."])})
        rc, text = self.convert([main, more], "--family", "0", "--name", "Sys", "--size", "12", "--nfnt-id", "12")
        self.assertEqual(rc, 0)
        f = Font(resources(text)[("NFNT", 12)][1])
        self.assertEqual(f.firstChar, 0x11)           # kCommandCharCode
        self.assertEqual(f.advance(0x11), 7)          # from the first font that has it
        self.assertEqual(f.advance(0x12), 8)          # kCheckCharCode from the second font
        self.assertEqual(f.advance(0x80), 6)          # Mac OS Roman $80 is A with diaeresis
        for code in (0x14, 0xF0):                      # the logo of the project, not the main font's U+F8FF (advance 8)
            self.assertEqual(f.advance(code), 10, "$%02X" % code)
            self.assertEqual(f.picture(code)[6:8], [".#.#", "..#"], "$%02X" % code)   # drawn one pixel in from the origin

    def test_null_tab_and_return(self):
        # a font with a space has these three codes, which are not drawn as the missing glyph
        main = bdf({0x20: (5, 0, 0, []), 0x41: (6, 0, 0, ["#"]), 0xFFFE: (4, 0, 0, ["###"])}, default=0xFFFE)
        rc, text = self.convert([main], "--family", "1", "--name", "X")
        self.assertEqual(rc, 0)
        f = Font(resources(text)[("NFNT", 128 + 10)][1])
        self.assertEqual(f.firstChar, 0)
        for code, advance in ((0x00, 0), (0x0D, 0), (0x09, 5)):
            self.assertEqual(f.advance(code), advance, "$%02X" % code)
            self.assertEqual(f.picture(code), [""] * 10, "$%02X" % code)
        self.assertEqual(f.advance(0x0A), 4)          # any other control character is the missing glyph

    def test_errors(self):
        no_default = bdf({0x41: (6, 0, 0, ["#"])})
        self.assertEqual(self.convert([no_default], "--family", "1", "--name", "X")[0], 1)
        too_tall = bdf({0x41: (6, 0, 0, ["#"] * 12), 0: (3, 0, 0, ["#"])}, default=0)
        self.assertEqual(self.convert([too_tall], "--family", "1", "--name", "X")[0], 1)
        good = bdf({0x41: (6, 0, 0, ["#"]), 0: (3, 0, 0, ["#"])}, default=0)
        self.assertEqual(self.convert([good], "--family", "1", "--name", 'A "quoted" name')[0], 1)
        self.assertEqual(self.convert([good], "--family", "1", "--name", "X", "--size", "0")[0], 1)

    def test_deterministic(self):
        good = bdf({0x41: (6, 0, 0, ["#.#"]), 0: (3, 0, 0, ["#"])}, default=0)
        self.assertEqual(self.convert([good], "--family", "2", "--name", "Y"), self.convert([good], "--family", "2", "--name", "Y"))


class ShippedFontTest(unittest.TestCase):
    def test_system_font(self):
        if not SHIPPED:
            self.skipTest("no SystemFont.r given")
        with open(SHIPPED) as f:
            res = resources(f.read())
        fname, fond = res[("FOND", 0)]
        size, style, nfnt_id = struct.unpack(">hhh", fond[54:60])
        self.assertEqual((size, style), (12, 0))
        f = Font(res[("NFNT", nfnt_id)][1])
        self.assertTrue(f.length_ok)
        self.assertEqual(f.fRectHeight, f.ascent + f.descent)
        self.assertEqual(f.ascent + f.descent + f.leading, 16)   # a classic menu item's line (MenuTracking.m)
        for code in (0x11, 0x12, 0x13, 0x20, 0x41, 0x61, 0x80, 0xA5):
            self.assertNotEqual(f.ow[code - f.firstChar], 0xFFFF, "no glyph for $%02X" % code)
        for code, advance in ((0x00, 0), (0x0D, 0), (0x09, f.advance(0x20))):
            self.assertEqual(f.advance(code), advance, "$%02X" % code)
            self.assertEqual(f.picture(code), [""] * 16, "$%02X" % code)
        # $14 and $F0 draw Darling's own logo (SystemFontSymbols.bdf), 11 by 11 pixels on the baseline, advance 13: a Macintosh with
        # a screen on a penguin's feet, a head above it
        expected = [""] * 2 + ["." + r.rstrip(".") for r in LOGO] + [""] * 3
        for code in (0x14, 0xF0):
            self.assertEqual(f.advance(code), 13, "$%02X" % code)
            self.assertEqual(f.picture(code), expected, "$%02X" % code)


if __name__ == "__main__":
    CONVERTER = sys.argv[1]
    if len(sys.argv) > 2:
        SHIPPED = sys.argv[2]
    unittest.main(argv=sys.argv[:1])
