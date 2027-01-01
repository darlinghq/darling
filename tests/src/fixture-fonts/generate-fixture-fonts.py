#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""Generate the fonts of the text tests with FontTools (MIT).

Usage: python generate-fixture-fonts.py OUTPUT_DIRECTORY (fixture-fonts)
Writes DarlingTestHan.ttf, with a square for U+4E2D alone, and DarlingTestEmoji.ttf: a colour bitmap (sbix) font with a plain red square for each code point the tests use,
and one glyph for each of their sequences, composed by 'ccmp' ligatures. 1000 units per em.
"""
import os
import pathlib
import struct
import sys
import zlib

from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import newTable
from fontTools.ttLib.tables.sbixGlyph import Glyph as SbixGlyph
from fontTools.ttLib.tables.sbixStrike import Strike

# The characters of the sequences and the single emoji.
CHARACTERS = [0x31, 0xA9, 0x200D, 0x20E3, 0x231A, 0x2705, 0x2714, 0x2764, 0x2B50, 0xFE0F,
              0x1F1E8, 0x1F1E9, 0x1F1EA, 0x1F1F4, 0x1F1F7, 0x1F1FF, 0x1F321, 0x1F3FD, 0x1F44D,
              0x1F467, 0x1F468, 0x1F469, 0x1F525, 0x1F600, 0x1F680]
# Joiners and selectors draw nothing on their own.
INVISIBLE = [0x200D, 0xFE0F]
SEQUENCES = [
    [0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467],
    [0x1F468, 0x200D, 0x1F469],
    [0x1F1E8, 0x1F1FF], [0x1F1E9, 0x1F1EA], [0x1F1F7, 0x1F1F4],
    [0x31, 0xFE0F, 0x20E3], [0x31, 0x20E3],
    [0x1F44D, 0x1F3FD],
    [0x2764, 0xFE0F, 0x200D, 0x1F525], [0x2764, 0x200D, 0x1F525],
    [0xA9, 0xFE0F], [0x2714, 0xFE0F], [0x2764, 0xFE0F],
]


def name(code):
    return "u%04X" % code


def png():
    """A 16x16 opaque red PNG."""
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))
    row = b"\x00" + b"\xff\x00\x00\xff" * 16
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 16, 16, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(row * 16)) + chunk(b"IEND", b""))


def builder_for(family, names, cmap, advances, outlines=None):
    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder(names)
    builder.setupCharacterMap(cmap)
    if outlines is not None:
        builder.setupGlyf(outlines)
    builder.setupHorizontalMetrics({n: (advances(n), 0) for n in names})
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupNameTable({
        "familyName": family, "styleName": "Regular",
        "uniqueFontIdentifier": family + "-Regular", "fullName": family + " Regular",
        "psName": family + "-Regular", "version": "Version 1.0",
    })
    builder.setupOS2(sTypoAscender=800, sTypoDescender=-200,
                     usWinAscent=800, usWinDescent=200, sCapHeight=700, sxHeight=500)
    builder.setupPost()
    return builder


def build_han(path):
    pen = TTGlyphPen(None)
    pen.moveTo((100, 0))
    pen.lineTo((900, 0))
    pen.lineTo((900, 700))
    pen.lineTo((100, 700))
    pen.closePath()
    square = pen.glyph()
    names = [".notdef", name(0x4E2D)]
    builder_for("DarlingTestHan", names, {0x4E2D: name(0x4E2D)}, lambda n: 1000,
                {n: square for n in names}).save(path)


def build_emoji(path):
    ligatures = {"_".join(name(c) for c in s): [name(c) for c in s] for s in SEQUENCES}
    names = [".notdef"] + [name(c) for c in CHARACTERS] + list(ligatures)
    invisible = [name(c) for c in INVISIBLE]
    # bitmap only: no outline table
    font = builder_for("DarlingTestEmoji", names, {c: name(c) for c in CHARACTERS},
                       lambda n: 0 if n in invisible else 1100).font
    sbix = newTable("sbix")
    sbix.version = 1
    sbix.flags = 1
    strike = Strike(ppem=16, resolution=72)
    for glyph in names[1:]:
        if glyph not in invisible:
            strike.glyphs[glyph] = SbixGlyph(glyphName=glyph, graphicType="png ", imageData=png())
    sbix.strikes = {16: strike}
    font["sbix"] = sbix
    addOpenTypeFeaturesFromString(font, "languagesystem DFLT dflt;\nfeature ccmp {\n" + "".join(
        "    sub %s by %s;\n" % (" ".join(parts), ligature) for ligature, parts in ligatures.items()) + "} ccmp;\n")
    font.save(path)


if __name__ == "__main__":
    os.environ.setdefault("SOURCE_DATE_EPOCH", "1767052800")
    build_han(pathlib.Path(sys.argv[1]) / "DarlingTestHan.ttf")
    build_emoji(pathlib.Path(sys.argv[1]) / "DarlingTestEmoji.ttf")
