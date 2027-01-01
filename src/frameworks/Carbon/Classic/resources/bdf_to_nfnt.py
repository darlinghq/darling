#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Converts a bitmap font in the BDF format (X Window System Bitmap Distribution Format 2.1) into the Rez source of a
classic Mac OS bitmapped font ('NFNT') and the font family ('FOND') that names it, for ClassicSystem.rsrc.

usage: bdf_to_nfnt.py --family ID --name NAME [--size POINTS] [--nfnt-id ID] [--notice TEXT] OUT.r FONT.bdf [MORE.bdf ...]

The characters are the Mac OS Roman character set from $20 to $FF ($7F excluded), and three of the control codes the Menu
Manager draws from the system font (Fonts.h: kCommandCharCode $11, kCheckCharCode $12, kDiamondCharCode $13, and
kAppleLogoCharCode $14), taken from the Unicode characters they stand for. $14 and $F0 (the Apple logo's places) show
Darling's own logo, U+E800 of a BDF; the Apple logo, U+F8FF, is never taken. A character comes from the first BDF that has it; one that none has is left out of the
font (it draws as the missing glyph). The missing glyph is the DEFAULT_CHAR of the first BDF.

The formats are Inside Macintosh: Text, Font Manager Reference: "The Bitmapped Font ('NFNT') Resource" (pp. 4-65 to 4-69)
and "The Font Family ('FOND') Resource" (pp. 4-87 to 4-90). Only 1-bit fonts without the optional tables are written.
"""
import argparse
import os
import struct
import sys

# The Menu Manager's marks in the system font (Fonts.h) and the Unicode characters they show. $14 (kAppleLogoCharCode, the
# Apple menu's title) and $F0 (the same logo in the Mac OS Roman set) show Darling's own logo, a glyph of SystemFontSymbols.bdf
# at the private use code point U+E800. It is not U+F8FF, the code point of the Apple logo in other fonts.
DARLING_LOGO = 0xE800
SPECIALS = {0x11: 0x2318, 0x12: 0x2713, 0x13: 0x25C6, 0x14: DARLING_LOGO, 0xF0: DARLING_LOGO}


class BDFError(Exception):
    pass


def read_bdf(path):
    """Returns (properties, glyphs by code point). A glyph is (advance, (w, h, xoff, yoff), rows), rows top first, each an
    integer whose most significant of w bits is the leftmost pixel."""
    props, glyphs, glyph = {}, {}, None
    with open(path, encoding="latin-1") as f:
        lines = f.read().splitlines()
    i = 0
    while i < len(lines):
        words = lines[i].split()
        i += 1
        if not words:
            continue
        key = words[0]
        if glyph is None:
            if key == "STARTCHAR":
                glyph = {}
            elif key in ("FONT_ASCENT", "FONT_DESCENT", "DEFAULT_CHAR") and len(words) == 2:
                props[key] = int(words[1])
            elif key == "SIZE":
                props["SIZE"] = int(words[1])
            continue
        if key == "ENCODING":
            glyph["code"] = int(words[1])
        elif key == "DWIDTH":
            glyph["advance"] = int(words[1])
        elif key == "BBX":
            glyph["bbx"] = tuple(int(w) for w in words[1:5])
        elif key == "BITMAP":
            if "bbx" not in glyph:
                raise BDFError("%s:%d: BITMAP before BBX" % (path, i))
            w, h = glyph["bbx"][0], glyph["bbx"][1]
            rows = []
            for _ in range(h):
                text = lines[i].strip()
                i += 1
                bits = len(text) * 4
                if bits < w:
                    raise BDFError("%s:%d: a bitmap row is narrower than the BBX" % (path, i))
                rows.append(int(text, 16) >> (bits - w))
            glyph["rows"] = rows
        elif key == "ENDCHAR":
            if "code" not in glyph or "advance" not in glyph or "rows" not in glyph:
                raise BDFError("%s:%d: a glyph without ENCODING, DWIDTH or BITMAP" % (path, i))
            if glyph["code"] >= 0:
                glyphs[glyph["code"]] = (glyph["advance"], glyph["bbx"], glyph["rows"])
            glyph = None
    if glyph is not None:
        raise BDFError("%s: the last glyph has no ENDCHAR" % path)
    for key in ("FONT_ASCENT", "FONT_DESCENT"):
        if key not in props:
            raise BDFError("%s: no %s property" % (path, key))
    return props, glyphs


def mac_roman_code_points():
    """{Mac OS Roman code: Unicode code point} of the characters the font holds"""
    table = dict(SPECIALS)
    for code in range(0x20, 0x100):
        # $F0 is the Apple logo (U+F8FF in Unicode's private use area): a trademark, never taken from a font; SPECIALS
        # gives $F0 Darling's logo instead
        if code not in (0x7F, 0xF0):
            table[code] = ord(bytes([code]).decode("mac_roman"))
    return table


def build_nfnt(fonts, ascent, descent, leading):
    """The 'NFNT' resource of the glyphs (a dict code -> glyph) and the missing glyph"""
    glyphs, missing = fonts
    codes = sorted(glyphs)
    first, last = codes[0], codes[-1]
    order = [glyphs.get(c) for c in range(first, last + 1)] + [missing]
    present = [g for g in order if g]
    kern_max = min(0, min(g[1][2] for g in present))
    height = ascent + descent

    # the strike: the images side by side; a glyph's columns are its BBX's
    locations, position, columns = [], 0, []
    for g in order:
        locations.append(position)
        if not g:
            continue
        w, h, xoff, yoff = g[1]
        top = ascent - (yoff + h)   # the strike row of the BBX's top row
        if top < 0 or top + h > height:
            raise BDFError("a glyph does not fit between the ascent %d and the descent %d" % (ascent, descent))
        for column in range(w):
            bits = 0
            for r, row in enumerate(g[2]):
                if (row >> (w - 1 - column)) & 1:
                    bits |= 1 << (top + r)
            columns.append(bits)
        position += w
    locations.append(position)
    row_words = max(1, (position + 15) // 16)
    strike = bytearray(row_words * 2 * height)
    for x, bits in enumerate(columns):
        for y in range(height):
            if (bits >> y) & 1:
                strike[y * row_words * 2 + x // 8] |= 0x80 >> (x % 8)

    ow = []
    for g in order:
        if not g:
            ow.append(0xFFFF)
            continue
        offset = g[1][2] - kern_max
        if not 0 <= offset <= 255 or not 0 <= g[0] <= 255:
            raise BDFError("a glyph's offset or advance does not fit in a byte")
        ow.append((offset << 8) | g[0])
    ow.append(0xFFFF)

    wid_max = max(g[0] for g in present)
    f_rect_width = max(g[1][2] + g[1][0] for g in present) - kern_max
    header_size = 26
    ow_offset = header_size + len(strike) + 2 * len(locations)
    ow_t_loc = (ow_offset - 16) // 2
    if ow_t_loc > 0x7FFF:
        raise BDFError("the font is too large for a 16-bit owTLoc")
    font_type = 0x1000   # proportional, 1 bit deep, no optional tables (bit 12 is reserved and set)
    header = struct.pack(">hhhhhhhhhhhhh", font_type, first, last, wid_max, kern_max, -descent, f_rect_width, height,
                         ow_t_loc, ascent, descent, leading, row_words)
    return (header + bytes(strike) + struct.pack(">%dH" % len(locations), *locations) +
            struct.pack(">%dH" % len(ow), *ow)), first, last, wid_max


def fixed_4_12(value):
    """A 1-point measurement in the 4.12 fixed-point format of the family record"""
    return max(0, min(0x7FFF, round(value * 4096)))


def build_fond(family, size, nfnt_id, first, last, ascent, descent, leading, wid_max):
    flags = 0x4000   # no family fractional-width table; proportional
    header = struct.pack(">HhhhHHHHIII", flags, family, first, last, fixed_4_12(ascent / size),
                         fixed_4_12(descent / size), fixed_4_12(leading / size), fixed_4_12(wid_max / size), 0, 0, 0)
    header += bytes(18)                    # ffProperty: no extra width for the styles
    header += struct.pack(">hhh", 0, 0, 0)  # ffIntl, ffVersion 0 (no width tables)
    assert len(header) == 52
    return header + struct.pack(">hhhh", 0, size, 0, nfnt_id)


def hex_lines(data, indent="\t"):
    out = []
    for i in range(0, len(data), 32):
        chunk = data[i:i + 32].hex().upper()
        out.append('%s$"%s"' % (indent, " ".join(chunk[j:j + 4] for j in range(0, len(chunk), 4))))
    return "\n".join(out)


def rez_string(text):
    if '"' in text or "\\" in text or not text.isprintable():
        raise BDFError("a resource name may not hold quotes, backslashes or control characters")
    return text


def convert(args):
    sources = [read_bdf(p) for p in args.fonts]
    props = sources[0][0]
    ascent, descent = props["FONT_ASCENT"], props["FONT_DESCENT"]
    glyphs = {}
    for code, point in mac_roman_code_points().items():
        for _, font in sources:
            if point in font:
                glyphs[code] = font[point]
                break
    if 0x20 in glyphs:
        # A font for text always has these codes (IM volume I, Font Manager, "Characters in a Font"): null and return with no
        # width, the tab as a space
        glyphs[0x00] = glyphs[0x0D] = (0, (0, 0, 0, 0), [])
        glyphs[0x09] = glyphs[0x20]
    default = props.get("DEFAULT_CHAR")
    missing = sources[0][1].get(default) if default is not None else None
    if missing is None:
        raise BDFError("%s: the DEFAULT_CHAR glyph (the missing glyph) is not in the font" % args.fonts[0])
    if not glyphs:
        raise BDFError("no glyph of the Mac OS Roman character set is in the fonts")
    nfnt, first, last, wid_max = build_nfnt((glyphs, missing), ascent, descent, args.leading)
    fond = build_fond(args.family, args.size, args.nfnt_id, first, last, ascent, descent, args.leading, wid_max)
    lost = [c for c in sorted(mac_roman_code_points()) if c not in glyphs]
    name = rez_string(args.name)
    text = ["// Generated by bdf_to_nfnt.py; edit the sources and run it again, not this file.",
            "// bdf_to_nfnt.py --family %d --name \"%s\" --size %d --nfnt-id %d --leading %d OUT %s" %
            (args.family, name, args.size, args.nfnt_id, args.leading, " ".join(os.path.basename(p) for p in args.fonts))]
    for line in args.notice or []:
        text.append("// " + line)
    text.append("// Characters without a glyph (they draw as the missing glyph): %s" %
                (" ".join("$%02X" % c for c in lost) or "none"))
    text.append("data 'NFNT' (%d, \"%s %d\") {" % (args.nfnt_id, name, args.size))
    text.append(hex_lines(nfnt))
    text.append("};")
    text.append("data 'FOND' (%d, \"%s\") {" % (args.family, name))
    text.append(hex_lines(fond))
    text.append("};")
    return "\n".join(text) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(description="BDF to classic 'NFNT' and 'FOND' Rez source")
    parser.add_argument("--family", type=int, required=True, help="the family number (the 'FOND' ID)")
    parser.add_argument("--name", required=True, help="the family name (the 'FOND' resource name)")
    parser.add_argument("--size", type=int, help="the point size (default: the BDF's SIZE)")
    parser.add_argument("--nfnt-id", type=int, help="the 'NFNT' ID (default: 128 * family + size)")
    parser.add_argument("--leading", type=int, default=0, help="the leading in pixels (default 0)")
    parser.add_argument("--notice", action="append", help="a comment line for the output (copyright, licence)")
    parser.add_argument("out")
    parser.add_argument("fonts", nargs="+")
    args = parser.parse_args(argv)
    try:
        if args.size is None:
            args.size = read_bdf(args.fonts[0])[0].get("SIZE", 12)
        if args.nfnt_id is None:
            args.nfnt_id = 128 * args.family + args.size
        if not -32768 <= args.nfnt_id <= 32767 or not -32768 <= args.family <= 32767 or not 1 <= args.size <= 127:
            raise BDFError("the family, size or NFNT ID is out of range")
        text = convert(args)
    except (BDFError, OSError, ValueError) as e:
        print("bdf_to_nfnt.py: %s" % e, file=sys.stderr)
        return 1
    with open(args.out, "w") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
