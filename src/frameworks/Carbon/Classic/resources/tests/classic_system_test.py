#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks ClassicSystem.rsrc, the resource file Rez builds from the .r sources next to this directory.

usage: classic_system_test.py CLASSICSYSTEM.RSRC

The file is read with the reader below, which follows IM Volume I, The Resource Manager, "Format of a Resource File",
pp. I-128 to I-130 and shares no code with Rez, so a bug in Rez's writer shows up here. Every expected value is
written out again here from the Inside Macintosh passage named in the .r file that defines the resource, or from the
formulas in that file's comments, and compared byte for byte, so a change to a source file that does not match
fails the test. The test prints only failures.
"""
import struct
import sys

failures = []


def check(name, ok, detail=""):
    if not ok:
        failures.append(name)
        print("FAIL: %s %s" % (name, detail))


def popcount(bs):
    return sum(bin(b).count("1") for b in bs)


def read_fork(data):
    """Returns {(type, id): (name, attributes, bytes)} and checks the header, map and offsets on the way."""
    check("fork: size", len(data) >= 256, len(data))
    data_off, map_off, data_len, map_len = struct.unpack(">IIII", data[:16])
    check("fork: data starts after the 256-byte header", data_off == 256, data_off)
    check("fork: map follows the data", map_off == data_off + data_len, (map_off, data_off, data_len))
    check("fork: map ends the file", map_off + map_len == len(data), (map_off, map_len, len(data)))
    check("fork: the map starts with 16 reserved bytes, zero or a copy of the header",
          data[map_off:map_off + 16] in (bytes(16), data[:16]))
    type_list_off, name_list_off, n_types = struct.unpack(">HHH", data[map_off + 24:map_off + 30])
    n_types = (n_types + 1) & 0xFFFF
    check("fork: type list follows the map header", type_list_off == 28, type_list_off)
    out = {}
    types_at = map_off + type_list_off
    n_check = struct.unpack(">H", data[types_at:types_at + 2])[0]
    check("fork: type count is stored twice", (n_check + 1) & 0xFFFF == n_types)
    for i in range(n_types):
        t, count, ref_off = struct.unpack(">4sHH", data[types_at + 2 + i * 8:types_at + 10 + i * 8])
        for j in range(count + 1):
            r = types_at + ref_off + j * 12
            rid, name_off, attr_and_off, _handle = struct.unpack(">hHII", data[r:r + 12])
            attrs, off = attr_and_off >> 24, attr_and_off & 0xFFFFFF
            n = struct.unpack(">I", data[data_off + off:data_off + off + 4])[0]
            body = data[data_off + off + 4:data_off + off + 4 + n]
            check("fork: %r %d lies in the data area" % (t, rid), off + 4 + n <= data_len)
            name = None
            if name_off != 0xFFFF:
                p = map_off + name_list_off + name_off
                name = data[p + 1:p + 1 + data[p]].decode("mac_roman")
            check("fork: %r %d is listed once" % (t, rid), (t, rid) not in out)
            check("fork: %r %d has no attributes (not purgeable, not in the system heap)" % (t, rid), attrs == 0, attrs)
            out[(t.decode("ascii"), rid)] = (name, attrs, body)
    return out


# --- 'PAT#' -------------------------------------------------------------------------------------------------------
def pat_checks(res):
    name, attrs, d = res[("PAT#", 0)]
    check("PAT# 0: name", name == "Darling standard patterns", name)
    count = struct.unpack(">H", d[:2])[0]
    check("PAT# 0: count", count == 38, count)
    check("PAT# 0: size is 2 + 8 * count (IM I p. I-476)", len(d) == 2 + 8 * count, len(d))
    pats = [d[2 + 8 * i:10 + 8 * i] for i in range(count)]
    if len(pats) != 38:
        return
    # The positions of the QuickDraw globals in the list of Inside Macintosh (Imaging With QuickDraw, Figure 3-28)
    fixed = {1: "ffffffffffffffff", 3: "77dd77dd77dd77dd", 4: "aa55aa55aa55aa55", 20: "0000000000000000",
             23: "8822882288228822"}
    for i, want in fixed.items():
        check("PAT# 0: pattern %d is the QuickDraw global" % i, pats[i - 1].hex() == want, pats[i - 1].hex())
    check("PAT# 0: no pattern is listed twice", len(set(pats)) == len(pats))
    # Roles by position in the same figure: vertical lines have equal rows, horizontal lines uniform rows
    for i in (6, 8):
        check("PAT# 0: pattern %d is vertical lines" % i, len(set(pats[i - 1])) == 1, pats[i - 1].hex())
    for i in (25, 27):
        check("PAT# 0: pattern %d is horizontal lines" % i, set(pats[i - 1]) == {0x00, 0xFF}, pats[i - 1].hex())


def cursor(res, rid):
    name, attrs, d = res[("CURS", rid)]
    check("CURS %d: size is 16 data words, 16 mask words and a Point" % rid, len(d) == 68, len(d))
    words = struct.unpack(">34h", d[:68])
    data = [w & 0xFFFF for w in words[:16]]
    mask = [w & 0xFFFF for w in words[16:32]]
    return name, data, mask, (words[32], words[33])  # (v, h)


def grown(rows):
    """The image grown by one pixel in every direction (the mask rule in Cursors.r)."""
    out = []
    for y in range(16):
        w = 0
        for dy in (-1, 0, 1):
            if 0 <= y + dy < 16:
                r = rows[y + dy]
                w |= r | (r << 1) | (r >> 1)
        out.append(w & 0xFFFF)
    return out


def curs_checks(res):
    for rid, name in ((1, "iBeamCursor"), (2, "crossCursor"), (3, "plusCursor"), (4, "watchCursor")):
        got, data, mask, hot = cursor(res, rid)
        check("CURS %d: name is IM's constant (Toolbox Essentials p. 2-63)" % rid, got == name, got)
        check("CURS %d: the image is not blank" % rid, any(data))
        check("CURS %d: the mask covers the image (data 1, mask 0 would be 'inverse')" % rid,
              all(d & ~m == 0 for d, m in zip(data, mask)))
        check("CURS %d: the hot spot is inside the image" % rid, 0 <= hot[0] <= 16 and 0 <= hot[1] <= 16, hot)
        if rid != 4:
            check("CURS %d: the mask is the image grown by one pixel" % rid, mask == grown(data),
                  [hex(w) for w in mask])
    _, data, mask, hot = cursor(res, 1)
    check("CURS 1: I-beam image", data == [0, 0, 0x0FF0] + [0x0180] * 10 + [0x0FF0, 0, 0], [hex(w) for w in data])
    check("CURS 1: hot spot (v, h) is the centre", hot == (8, 8), hot)
    _, data, mask, hot = cursor(res, 2)
    check("CURS 2: crosshair image", data == [0, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x7FFE] +
          [0x0100] * 7 + [0], [hex(w) for w in data])
    check("CURS 2: hot spot is the crossing", hot == (7, 7), hot)
    _, data, mask, hot = cursor(res, 3)
    check("CURS 3: the plus covers 80 pixels", sum(bin(w).count("1") for w in data) == 80)
    check("CURS 3: hot spot is the centre (IM I, p. I-147: the plus sign's centre is (8,8))", hot == (8, 8), hot)
    _, data, mask, hot = cursor(res, 4)
    check("CURS 4: hot spot (v, h) is the centre", hot == (8, 8), hot)
    check("CURS 4: the mask is filled where the image is not (the watch face is white)",
          sum(bin(w).count("1") for w in mask) > sum(bin(w).count("1") for w in data) + 20)


# --- 'ICON' -------------------------------------------------------------------------------------------------------
def icon_checks(res):
    # IM: Toolbox Essentials, Dialog Manager, pp. 6-109 and 6-111: stopIcon 0, noteIcon 1, cautionIcon 2 are 'ICON'
    # resources; 'ICON' is 32 rows of 4 bytes (Figure 7-23, p. 7-65).
    rows = {}
    for rid, name, black in ((0, "stopIcon", 600), (1, "noteIcon", 238), (2, "cautionIcon", 282)):
        got, attrs, d = res[("ICON", rid)]
        check("ICON %d: name is IM's constant" % rid, got == name, got)
        check("ICON %d: 32 by 32 pixels, 128 bytes" % rid, len(d) == 128, len(d))
        check("ICON %d: %d black pixels" % (rid, black), popcount(d) == black, popcount(d))
        rows[rid] = [int.from_bytes(d[4 * y:4 * y + 4], "big") for y in range(32)]
        check("ICON %d: the border rows and columns are white (it fits the 32 by 32 box)" % rid,
              rows[rid][0] == 0 and rows[rid][31] == 0 and all(r & 0x80000001 == 0 for r in rows[rid]))

    def mirror(w):
        return int("{:032b}".format(w)[::-1], 2)
    check("ICON 0: the stop sign is symmetric left to right and top to bottom",
          all(mirror(r) == r for r in rows[0]) and rows[0] == rows[0][::-1])
    check("ICON 0: the white bar (rows 13 to 18) is inside a black frame",
          all(rows[0][y] == int("0" + "1" * 5 + "0" * 20 + "1" * 5 + "0", 2) for y in range(13, 19)))
    check("ICON 2: the caution triangle is symmetric left to right", all(mirror(r) == r for r in rows[2]))
    check("ICON 2: the triangle's base is three solid rows of 26, 28 and 30 pixels",
          [bin(rows[2][y]).count("1") for y in (27, 28, 29)] == [26, 28, 30])
    check("ICON 1: the three icons differ", len({tuple(r) for r in rows.values()}) == 3)


# --- 'KCHR' -------------------------------------------------------------------------------------------------------
# Virtual key codes of the U.S. Apple Keyboard II (IM: Text, Appendix C, Figures C-1 and C-2, p. C-5), with the
# unshifted and shifted legends of the printing keys.
LETTER_VK = dict(zip("asdfhgzxcvbqweryt", [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 17]))
LETTER_VK.update(o=31, u=32, i=34, p=35, l=37, j=38, k=40, n=45, m=46)
SYMBOL_KEYS = [(50, "`", "~"), (18, "1", "!"), (19, "2", "@"), (20, "3", "#"), (21, "4", "$"), (23, "5", "%"),
               (22, "6", "^"), (26, "7", "&"), (28, "8", "*"), (25, "9", "("), (29, "0", ")"), (27, "-", "_"),
               (24, "=", "+"), (33, "[", "{"), (30, "]", "}"), (42, "\\", "|"), (41, ";", ":"), (39, "'", '"'),
               (43, ",", "<"), (47, ".", ">"), (44, "/", "?")]
KEYPAD = {82: "0", 83: "1", 84: "2", 85: "3", 86: "4", 87: "5", 88: "6", 89: "7", 91: "8", 92: "9", 65: ".", 67: "*",
          69: "+", 78: "-", 75: "/", 81: "="}
# Non-text keys: IM: Text Appendix A Tables A-1 and A-2 (pp. A-6 to A-8) and TextEdit Listing 2-6 (p. 2-38).
SPECIAL = {36: 0x0D, 48: 0x09, 49: 0x20, 51: 0x08, 53: 0x1B, 117: 0x7F, 76: 0x03, 71: 0x1B, 123: 0x1C, 124: 0x1D,
           125: 0x1F, 126: 0x1E, 114: 0x05, 115: 0x01, 116: 0x0B, 119: 0x04, 121: 0x0C}
SPECIAL.update({vk: 0x10 for vk in (122, 120, 99, 118, 96, 97, 98, 100, 101, 109, 103, 111, 105, 107, 113)})
CMD, SHIFT, CAPS, OPT, CTRL, RSHIFT = 0x0100, 0x0200, 0x0400, 0x0800, 0x1000, 0x2000
# The five dead keys: the key code, the accent they give alone (Standard Roman, Table A-3) and the completions, from
# the character names of Table A-3 (IM: Text pp. A-9 to A-16): LATIN SMALL LETTER A ACUTE is $87 and so on.
DEAD = {
    "acute": (14, 0xAB, {"a": 0x87, "e": 0x8E, "i": 0x92, "o": 0x97, "u": 0x9C, "A": 0xE7, "E": 0x83, "I": 0xEA,
                         "O": 0xEE, "U": 0xF2}),
    "circumflex": (34, 0xF6, {"a": 0x89, "e": 0x90, "i": 0x94, "o": 0x99, "u": 0x9E, "A": 0xE5, "E": 0xE6, "I": 0xEB,
                              "O": 0xEF, "U": 0xF3}),
    "grave": (50, 0x60, {"a": 0x88, "e": 0x8F, "i": 0x93, "o": 0x98, "u": 0x9D, "A": 0xCB, "E": 0xE9, "I": 0xED,
                         "O": 0xF1, "U": 0xF4}),
    "diaeresis": (32, 0xAC, {"a": 0x8A, "e": 0x91, "i": 0x95, "o": 0x9A, "u": 0x9F, "y": 0xD8, "A": 0x80, "E": 0xE8,
                             "I": 0xEC, "O": 0x85, "U": 0x86, "Y": 0xD9}),
    "tilde": (45, 0xF7, {"a": 0x8B, "n": 0x96, "o": 0x9B, "A": 0xCC, "N": 0x84, "O": 0xCD}),
}


def expected_tables():
    """The six tables of Keyboard.r, from the rules in its comments and in IM: Text p. A-19."""
    kinds = ("base", "shift", "caps", "opt", "optshift", "ctrl")
    t = {k: [0] * 128 for k in kinds}
    for k in kinds:
        for vk, c in SPECIAL.items():
            t[k][vk] = c
        for vk, c in KEYPAD.items():
            t[k][vk] = ord(c)
    for ch, vk in LETTER_VK.items():
        t["base"][vk], t["shift"][vk], t["caps"][vk] = ord(ch), ord(ch.upper()), ord(ch.upper())
        t["opt"][vk], t["optshift"][vk], t["ctrl"][vk] = ord(ch), ord(ch.upper()), ord(ch) - 0x60
    for vk, plain, shifted in SYMBOL_KEYS:
        t["base"][vk], t["shift"][vk], t["caps"][vk] = ord(plain), ord(shifted), ord(plain)
        t["opt"][vk], t["optshift"][vk], t["ctrl"][vk] = ord(plain), ord(shifted), ord(plain)
    for k in ("opt", "optshift"):
        t[k][49] = 0xCA                               # option-space: the non-breaking space
    t["opt"][35] = 0xB9                               # option-p: pi (IM: Text p. C-24)
    for vk, accent, _ in DEAD.values():
        t["opt"][vk] = 0                              # a dead key
        t["optshift"][vk] = accent                    # option-shift gives the accent itself (IM: Text p. A-19)
    return [t[k] for k in kinds]


def expected_index():
    """Modifier byte to table number: command first, then control, option, shift, caps lock (Keyboard.r, KCHR-1)."""
    out = []
    for m in range(256):
        cmd, caps = m & 1, m >> 2 & 1
        shift, opt, ctrl = (m >> 1 | m >> 5) & 1, (m >> 3 | m >> 6) & 1, (m >> 4 | m >> 7) & 1
        out.append(0 if cmd else 5 if ctrl else (4 if shift else 3) if opt else 1 if shift else 2 if caps else 0)
    return bytes(out)


class Kchr:
    """The key-layout resource, parsed as IM: Text, Appendix C, Figure C-6, p. C-19."""

    def __init__(self, d):
        self.version = struct.unpack(">H", d[:2])[0]
        self.index = d[2:258]
        n = struct.unpack(">H", d[258:260])[0]
        self.tables = [d[260 + 128 * i:388 + 128 * i] for i in range(n)]
        p = 260 + 128 * n
        nd = struct.unpack(">H", d[p:p + 2])[0]
        p += 2
        self.dead = []
        for _ in range(nd):
            tn, vk, nc = struct.unpack(">BBH", d[p:p + 4])
            comp = [(d[p + 4 + 2 * i], d[p + 5 + 2 * i]) for i in range(nc)]
            q = p + 4 + 2 * nc
            self.dead.append((tn, vk, comp, d[q:q + 2]))
            p = q + 2
        self.end = p

    def translate(self, keycode, state):
        """KeyTranslate (IM: Text, pp. C-19 to C-21): returns (result, new state)."""
        mods, vk = keycode >> 8, keycode & 0x7F
        tn = self.index[mods]
        ch = self.tables[tn][vk]
        if state:
            _, _, comp, nomatch = self.dead[state - 1]
            for c, sub in comp:
                if c == ch:
                    return sub, 0
            return (nomatch[1] << 16) | ch, 0
        if ch:
            return ch, 0
        for i, (dt, dvk, _, _) in enumerate(self.dead):
            if dt == tn and dvk == vk:
                return 0, i + 1
        return 0, 0


def kchr_checks(res):
    name, attrs, d = res[("KCHR", 0)]
    k = Kchr(d)
    check("KCHR 0: size", len(d) == 1166, len(d))
    check("KCHR 0: version word 0", k.version == 0, k.version)
    check("KCHR 0: the dead-key table ends the resource", k.end == len(d), (k.end, len(d)))
    check("KCHR 0: six 128-byte tables", [len(t) for t in k.tables] == [128] * 6)
    want = expected_index()
    for m in range(256):
        check("KCHR 0: table-selection index for modifier byte $%02X" % m, k.index[m] == want[m],
              (k.index[m], want[m]))
    for n, (got, exp) in enumerate(zip(k.tables, expected_tables())):
        for vk in range(128):
            check("KCHR 0: table %d, key code %d" % (n, vk), got[vk] == exp[vk], (hex(got[vk]), hex(exp[vk])))
    check("KCHR 0: five dead-key records in the order acute, circumflex, grave, diaeresis, tilde",
          [(tn, vk) for tn, vk, _, _ in k.dead] == [(3, DEAD[a][0]) for a in ("acute", "circumflex", "grave",
                                                                                "diaeresis", "tilde")])
    for (tn, vk, comp, nomatch), acc in zip(k.dead, ("acute", "circumflex", "grave", "diaeresis", "tilde")):
        _, accent, comps = DEAD[acc]
        # a space completes to the accent (IM: Text p. A-19); then the completions in Table A-3
        check("KCHR 0: dead %s completions" % acc,
              comp[:1] == [(0x20, accent)] and sorted(comp[1:]) == sorted((ord(c), v) for c, v in comps.items()), comp)
        check("KCHR 0: dead %s no-match character is the accent, in the low byte" % acc,
              nomatch == bytes([0, accent]), nomatch.hex())
        check("KCHR 0: dead %s is a dead key in the option table (IM: Text p. C-20 step 3)" % acc,
              k.tables[tn][vk] == 0)

    def kt(mods, vk, state=0):
        return k.translate(mods | vk, state)
    # IM: Toolbox Essentials p. 2-40: the U.S. KCHR gives $6E for virtual key $2D, $4E with Shift.
    check("KCHR 0: key $2D is n", kt(0, 0x2D) == (0x6E, 0), kt(0, 0x2D))
    check("KCHR 0: key $2D with Shift is N", kt(SHIFT, 0x2D) == (0x4E, 0))
    check("KCHR 0: the right-hand Shift counts as Shift", kt(RSHIFT, 0x2D) == (0x4E, 0))
    # IM: Text p. A-19: Shift and Caps Lock are ignored when Command is held (and so is Option, KCHR-1).
    for mods in (CMD, CMD | SHIFT, CMD | CAPS, CMD | OPT, CMD | OPT | SHIFT):
        check("KCHR 0: Command with modifiers $%04X gives the plain letter" % mods, kt(mods, 0x2D) == (0x6E, 0))
    check("KCHR 0: Command-Option-E is not a dead key", kt(CMD | OPT, 14) == (0x65, 0))
    check("KCHR 0: Command-Option-P is p (IM: Text p. C-24)", kt(CMD | OPT, 35) == (0x70, 0))
    # dead keys: IM: Text pp. C-20 and A-19; Toolbox Essentials p. 2-111 (Option-E, then n, gives acute and n).
    check("KCHR 0: Option-E is a dead key", kt(OPT, 14) == (0, 1), kt(OPT, 14))
    check("KCHR 0: Option-E, e is e acute ($8E)", kt(0, 14, 1) == (0x8E, 0))
    check("KCHR 0: Option-E, E is E acute ($83)", kt(SHIFT, 14, 1) == (0x83, 0))
    check("KCHR 0: Option-E, n is the acute accent and n", kt(0, 0x2D, 1) == ((0xAB << 16) | 0x6E, 0), kt(0, 0x2D, 1))
    check("KCHR 0: Option-Caps Lock is the same as Option (IM p. A-19)", kt(OPT | CAPS, 14) == (0, 1))
    check("KCHR 0: Option-Shift-E is the accent itself (IM p. A-19)", kt(OPT | SHIFT, 14) == (0xAB, 0))
    for acc, (vk, accent, comps) in DEAD.items():
        st = kt(OPT, vk)[1]
        check("KCHR 0: dead %s: no character, a state" % acc, kt(OPT, vk)[0] == 0 and st != 0)
        check("KCHR 0: dead %s, space is the accent %02X" % (acc, accent), kt(0, 49, st) == (accent, 0))
        check("KCHR 0: Option-Shift-%s is the accent %02X" % (acc, accent), kt(OPT | SHIFT, vk) == (accent, 0))
        for c, v in comps.items():
            cvk, mods = LETTER_VK[c.lower()], SHIFT if c.isupper() else 0
            check("KCHR 0: dead %s, %s is %02X" % (acc, c, v), kt(mods, cvk, st) == (v, 0), kt(mods, cvk, st))
    check("KCHR 0: Option-space is the non-breaking space ($CA)", kt(OPT, 49) == (0xCA, 0))
    check("KCHR 0: Option-P is pi ($B9, IM: Text p. C-24)", kt(OPT, 35) == (0xB9, 0))
    check("KCHR 0: Option-Caps Lock-P is pi too (IM: Text p. A-19)", kt(OPT | CAPS, 35) == (0xB9, 0))


# --- 'itl0' and 'itl1' --------------------------------------------------------------------------------------------
def itl0_checks(res):
    name, attrs, d = res[("itl0", 0)]
    check("itl0 0: size is the 32 bytes of an Intl0Rec (IM: Text p. B-23)", len(d) == 32, len(d))
    (dec, thou, lst, c1, c2, c3, curr_fmt, order, short_fmt, sep, cycle, tfmt, morn, eve, tsep, suff, metric,
     vers) = struct.unpack(">cccccc BBB c BB 4s4s c 8s B H", d)
    check("itl0 0: decimal point, thousands and list separators (IM: Text p. B-24)",
          (dec, thou, lst) == (b".", b",", b";"), (dec, thou, lst))
    check("itl0 0: currency symbol is $", (c1, c2, c3) == (b"$", b"\0", b"\0"))
    check("itl0 0: currency format: symbol leads, minus sign, trailing and leading zero (p. B-25)",
          curr_fmt == 16 + 32 + 64 + 128, curr_fmt)
    check("itl0 0: dates are month-day-year (p. B-25), no century, no leading zeros, separator / (p. B-26)",
          (order, short_fmt, sep) == (0, 0, b"/"), (order, short_fmt, sep))
    check("itl0 0: 12-hour cycle with midnight as 12:00 (timeCycle12 = 255, p. B-26)", cycle == 255, cycle)
    check("itl0 0: leading zeros in minutes and seconds but not in hours (p. B-27)", tfmt == 0x60, tfmt)
    check("itl0 0: ' AM', ' PM' and the colon (p. B-27)",
          (morn, eve, tsep) == (b" AM\0", b" PM\0", b":"), (morn, eve, tsep))
    check("itl0 0: no 24-hour suffixes, not metric", suff == bytes(8) and metric == 0)
    check("itl0 0: region verUS (0), version 1 (p. B-27)", vers == 1, vers)
    # IM: Text p. B-22: in the U.S. the short date for Tuesday, December 3, 1946 is 12/3/46
    parts = {"m": 12, "d": 3, "y": 1946}
    fmt = {"m": "%02d" if short_fmt & 64 else "%d", "d": "%02d" if short_fmt & 32 else "%d",
           "y": "%d" if short_fmt & 128 else "%02d"}
    parts["y"] = parts["y"] if short_fmt & 128 else parts["y"] % 100
    got = sep.decode().join(fmt[c] % parts[c] for c in "mdy") if order == 0 else None
    check("itl0 0: the short date of December 3, 1946 is 12/3/46 (IM: Text p. B-22)", got == "12/3/46", got)


def itl1_checks(res):
    name, attrs, d = res[("itl1", 0)]
    check("itl1 0: size is 7 + 12 Str15, 4 bytes, 5 separators, the version and an RTS (IM: Text pp. B-29, B-32)",
          len(d) == 7 * 16 + 12 * 16 + 4 + 20 + 2 + 2, len(d))
    days = [d[16 * i + 1:16 * i + 1 + d[16 * i]].decode() for i in range(7)]
    months = [d[112 + 16 * i + 1:112 + 16 * i + 1 + d[112 + 16 * i]].decode() for i in range(12)]
    check("itl1 0: days run Sunday to Saturday (p. B-29)",
          days == "Sunday Monday Tuesday Wednesday Thursday Friday Saturday".split(), days)
    check("itl1 0: months run January to December (p. B-29)", months == (
        "January February March April May June July August September October November December").split(), months)
    check("itl1 0: every Str15 is padded with zeros to 16 bytes",
          all(d[16 * i + 1 + d[16 * i]:16 * i + 16] == bytes(15 - d[16 * i]) for i in range(19)))
    sup, fmt, lead0, abbr = d[304:308]
    seps = [d[308 + 4 * i:312 + 4 * i].split(b"\0")[0].decode() for i in range(5)]
    vers, rtn = struct.unpack(">HH", d[328:332])
    check("itl1 0: nothing suppressed, month-day-year (255), no leading zero, abbreviations of 3 (pp. B-29, B-30)",
          (sup, fmt, lead0, abbr) == (0, 255, 0, 3), (sup, fmt, lead0, abbr))
    check("itl1 0: region verUS (0), version 1; localRtn is RTS (p. B-32)", (vers, rtn) == (1, 0x4E75), (vers, rtn))
    # Table B-5, p. B-31: lngDateFmt 255 is st0 weekday st1 month st2 day st3 year st4. IM: Text p. B-28 gives the
    # U.S. long date of December 3, 1946 as "Tuesday, December 3, 1946".
    got = seps[0] + days[2] + seps[1] + months[11] + seps[2] + "3" + seps[3] + "1946" + seps[4]
    check("itl1 0: the long date of December 3, 1946 (IM: Text p. B-28)", got == "Tuesday, December 3, 1946", got)


# --- 'itl2' -------------------------------------------------------------------------------------------------------
class NBreak:
    """An NBreakTable (IM: Text pp. B-44 to B-47): a 16-byte header, the class table, the auxiliary class table, the
    backward and forward state tables."""

    def __init__(self, d):
        (self.flags1, self.flags2, self.version, self.class_off, self.aux_off, self.back_off, self.fwd_off,
         self.do_backup, self.length) = struct.unpack(">BBHHHHHHH", d[:16])
        self.d = d
        self.classes = d[self.class_off:self.class_off + 256]
        self.aux = d[self.aux_off:self.back_off]
        self.back = self.state_table(d[self.back_off:self.fwd_off])
        self.fwd = self.state_table(d[self.fwd_off:self.length])

    @staticmethod
    def state_table(t):
        """Figure B-9: a reserved word, one offset per state, then 12 action bytes per state (one per class)."""
        first = struct.unpack(">H", t[2:4])[0]
        n = first // 2 - 1
        offs = struct.unpack(">%dH" % n, t[2:2 + 2 * n])
        rows = [t[o:o + 12] for o in offs]
        assert struct.unpack(">H", t[:2])[0] == 0 and offs[-1] + 12 == len(t) and \
            all(offs[i + 1] - offs[i] == 12 for i in range(n - 1)), "state table layout"
        return rows

    def run(self, states, text, start, step):
        """The state machine of IM: Text p. B-49: returns the last marked offset when it exits (or the text ends).
        An action byte is the mark bit (bit 7) and the next state in bits 1 to 6 (Figure B-10); state 0 exits."""
        state, pos, mark = 1, start, start
        while 0 <= pos < len(text) if step > 0 else pos > 0:
            ch = text[pos if step > 0 else pos - 1]
            act = states[state - 1][self.classes[ch]]
            state = (act >> 1) & 0x3F
            pos += step
            if act & 0x80:
                mark = pos
            if state == 0:
                break
        return mark

# The Standard Roman letters (Table A-3 names containing LETTER, ligatures included) but for micro, pi and the
# modifier-letter accents $F6 and $FF, which are listed apart where they matter.
LETTERS = (list(range(0x41, 0x5B)) + list(range(0x61, 0x7B)) + list(range(0x80, 0xA0)) +
           [0xA7, 0xAE, 0xAF, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC4, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF, 0xD8, 0xD9, 0xDE, 0xDF] +
           list(range(0xE5, 0xF0)) + list(range(0xF1, 0xF6)))
BRK, NB, LET, NUM, MIDL, MIDLN, PRE, POST, MIDN, PREM, BLANK, CR = range(12)    # IM: Text Table B-6 (p. B-48)


def expected_classes():
    cl = [BRK] * 256
    for c in LETTERS + [0xB5, 0xB9, 0xAB, 0xAC] + list(range(0xF6, 0x100)):        # letters, ligatures, accents
        cl[c] = LET
    cl[0xCA] = NB
    for c in range(0x30, 0x3A):
        cl[c] = NUM
    cl[0x2D] = MIDL
    cl[0x27] = cl[0xD5] = MIDLN
    for c in (0x24, 0xA3, 0xB4, 0xDB):
        cl[c] = PRE
    for c in (0x25, 0xE4, 0xA2):
        cl[c] = POST
    cl[0x2C] = cl[0xDA] = MIDN
    cl[0x2E] = PREM
    cl[0x20] = cl[0x09] = cl[0x00] = BLANK
    cl[0x0D] = CR
    return bytes(cl)


def act(rows):
    """Rows {state: {class: (next state, mark)}} to action bytes, one 12-byte row per state (Figure B-10)."""
    return [bytes(((rows.get(s, {}).get(c, (0, 0))[1] << 7) | (rows.get(s, {}).get(c, (0, 0))[0] << 1)) for c in range(12))
            for s in range(1, max(rows) + 1)]


# The transitions of Darling's tables (PROVENANCE.md ITL-2). Word selection, forward: states are Table B-7 (p. B-48).
WS_FWD = {
    1: {BRK: (4, 1), NB: (1, 1), LET: (2, 1), NUM: (3, 1), MIDL: (4, 1), MIDLN: (4, 1), PRE: (5, 1), POST: (4, 1),
        MIDN: (4, 1), PREM: (5, 1), BLANK: (6, 1), CR: (10, 1)},
    2: {NB: (8, 1), LET: (2, 1), NUM: (2, 1), MIDL: (7, 0), MIDLN: (7, 0), PREM: (7, 0)},
    3: {NB: (8, 1), LET: (2, 1), NUM: (3, 1), MIDLN: (9, 0), POST: (4, 1), MIDN: (9, 0), PREM: (9, 0)},
    4: {NB: (8, 1)},
    5: {NB: (8, 1), NUM: (3, 1)},
    6: {NB: (11, 1), BLANK: (6, 1)},
    7: {LET: (2, 1)},
    8: {NB: (8, 1), LET: (2, 1), NUM: (3, 1)},
    9: {NUM: (3, 1)},
    10: {},
    11: {NB: (11, 1), BLANK: (6, 1)},
}
WS_BACK = {
    1: {BRK: (0, 1), NB: (1, 1), LET: (2, 1), NUM: (3, 1), MIDL: (0, 1), MIDLN: (0, 1), PRE: (0, 1), POST: (0, 1),
        MIDN: (0, 1), PREM: (0, 1), BLANK: (6, 1), CR: (0, 1)},
    2: {LET: (2, 1), NUM: (2, 1), MIDL: (7, 0), MIDLN: (7, 0), PREM: (7, 0)},
    3: {LET: (2, 1), NUM: (3, 1), MIDLN: (9, 0), PRE: (0, 1), MIDN: (9, 0), PREM: (9, 0)},
    4: {}, 5: {},
    6: {BLANK: (6, 1)},
    7: {LET: (2, 1)},
    8: {},
    9: {NUM: (3, 1)},
    10: {}, 11: {},
}
_word = {c: (2, 1) for c in range(12)}
_word.update({MIDL: (3, 1), BLANK: (4, 1), CR: (5, 1)})
LB_FWD = {1: dict(_word), 2: dict(_word), 3: {MIDL: (3, 1), BLANK: (4, 1), CR: (5, 1)}, 4: {BLANK: (4, 1)}, 5: {}}
_back = {c: (2, 1) for c in range(12)}
_back.update({BLANK: (4, 1), CR: (0, 1)})
_back2 = {c: (2, 1) for c in range(12)}
_back2.update({MIDL: (0, 0), BLANK: (0, 0), CR: (0, 0)})
_back4 = {c: (2, 1) for c in range(12)}
_back4.update({BLANK: (4, 1), CR: (0, 0)})
LB_BACK = {1: _back, 2: _back2, 3: {}, 4: _back4, 5: {}}


def itl2_checks(res):
    name, attrs, d = res[("itl2", 0)]
    w = struct.unpack(">32H", d[:64])
    (init, fetch, vernier, project, flag, exit_) = w[:6]
    check("itl2 0: the 6.0.4 or newer version flag is -1 (IM: Text p. B-37)", flag == 0xFFFF, flag)
    check("itl2 0: header format code 1 (the 7.0 header, p. B-37)", w[15] == 1, w[15])
    hooks = [init, fetch, vernier, project, exit_]
    lengths = [w[16], w[17], w[18], w[19], w[21]]
    # Technical Note 178: the default hook is CMP.W D0,D0; RTS ($B040 $4E75), which returns condition code EQ, "normal
    # processing" (IM: Text p. B-43 says a hook must set the codes).
    check("itl2 0: five 4-byte hooks after the header, each CMP.W D0,D0; RTS",
          hooks == [64, 68, 72, 76, 80] and lengths == [4] * 5 and all(d[h:h + 4] == b"\xb0\x40\x4e\x75" for h in hooks),
          (hooks, lengths))
    check("itl2 0: no character-type, case or strip tables, no script run table: offsets and lengths 0",
          w[6:11] == (0,) * 5 and w[13] == 0 and w[22:27] == (0,) * 5 and w[29:32] == (0, 0, 0), w)
    ws_off, lb_off, ws_len, lb_len = w[11], w[12], w[27], w[28]
    check("itl2 0: the word-selection and line-break tables follow the hooks and end the resource",
          (ws_off, lb_off, lb_off + lb_len) == (84, 84 + ws_len, len(d)), (ws_off, lb_off, ws_len, lb_len, len(d)))
    for what, off, ln in (("word-selection", ws_off, ws_len), ("line-break", lb_off, lb_len)):
        t = NBreak(d[off:off + ln])
        check("itl2 0: %s table: flags1 bit 7 set, a 1-byte script, length" % what,
              (t.flags1, t.flags2, t.length) == (0x80, 0, ln), (t.flags1, t.flags2, t.length))
        check("itl2 0: %s table: class table follows the header, the auxiliary class table is one zero word" % what,
              t.class_off == 16 and t.aux_off == 272 and t.aux == b"\0\0" and t.do_backup == 0)
        want_classes = expected_classes()
        for c in range(256):
            check("itl2 0: %s table: class of character $%02X" % (what, c), t.classes[c] == want_classes[c],
                  (t.classes[c], want_classes[c]))
        for nm, got, rows in (("backward", t.back, WS_BACK if what == "word-selection" else LB_BACK),
                              ("forward", t.fwd, WS_FWD if what == "word-selection" else LB_FWD)):
            want_rows = act(rows)
            check("itl2 0: %s table, %s: %d states" % (what, nm, len(want_rows)), len(got) == len(want_rows), len(got))
            for si, (g, e) in enumerate(zip(got, want_rows), 1):
                check("itl2 0: %s table, %s, state %d: action bytes" % (what, nm, si), g == e, (g.hex(), e.hex()))
        cls = t.classes
        # IM: Text Table B-6 (p. B-48): the classes of the U.S. word-selection table
        check("itl2 0: %s table: class numbers of Table B-6 (p. B-48)" % what,
              [cls[ord(c)] for c in "aZ7-'$%,. \r"] == [2, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11] and cls[0xCA] == 1 and
              cls[0x09] == 10 and cls[0x00] == 10 and cls[0x8E] == 2 and cls[0xD5] == 5 and cls[0xA3] == 6 and
              cls[0xB4] == 6 and cls[0xDB] == 6 and cls[0xE4] == 7 and cls[0xA2] == 7 and cls[0xDA] == 8 and
              cls[0xAB] == 2 and cls[ord("#")] == 0 and cls[ord("!")] == 0)
        for st in (t.back, t.fwd):
            check("itl2 0: %s table: action bytes use bit 7 and bits 1 to 6 only, states exist" % what,
                  all(a & 1 == 0 and (a >> 1 & 0x3F) <= len(st) for row in st for a in row))
        if what == "word-selection":
            check("itl2 0: word selection has the 11 states of Table B-7 (p. B-48)", len(t.fwd) == 11 and len(t.back) == 11)
            word = lambda s, i: s[i:t.run(t.fwd, s, i, 1)]
            # IM: Text Figure B-11 (p. B-50): "UH-327" selects "UH", "UH-oh." selects "UH-oh"
            check("itl2 0: word selection: UH-327 gives UH (Figure B-11)", word(b"UH-327", 0) == b"UH")
            check("itl2 0: word selection: UH-oh. gives UH-oh (Figure B-11)", word(b"UH-oh.", 0) == b"UH-oh")
            check("itl2 0: word selection: letters and digits, a number with a thousands separator, a currency amount",
                  [word(s, 0) for s in (b"abc123 x", b"12,345.67 x", b"$12.50 x", b"it's x", b"14% x")] ==
                  [b"abc123", b"12,345.67", b"$12.50", b"it's", b"14%"])
            check("itl2 0: word selection: blanks and a return are words of their own",
                  [word(s, 0) for s in (b"   x", b"\r\rx", b"(x")] == [b"   ", b"\r", b"("])
            check("itl2 0: word selection: a non-breaking space keeps the word going",
                  word(b"ab\xcacd ef", 0) == b"ab\xcacd")
            # backward: the start of the word that holds offset 5 of "UH-oh x"
            check("itl2 0: word selection, backward: the start of UH-oh is 0",
                  t.run(t.back, b"UH-oh x", 5, -1) == 0)
            check("itl2 0: word selection, backward: the start of the word 'ab' in 'x ab' is 2",
                  t.run(t.back, b"x ab", 4, -1) == 2)
        else:
            check("itl2 0: line breaking has 5 states" , len(t.fwd) == 5 and len(t.back) == 5)
            unit = lambda s: s[:t.run(t.fwd, s, 0, 1)]
            check("itl2 0: line break: a word with its trailing blanks; a break after a hyphen; a return ends a line",
                  [unit(s) for s in (b"hello  world", b"well-known", b"ab\rcd", b"a b")] ==
                  [b"hello  ", b"well-", b"ab\r", b"a "])
            check("itl2 0: line break, backward: the start of the unit holding offset 9 of 'hello  world' is 7",
                  t.run(t.back, b"hello  world", 9, -1) == 7)


# --- 'itl4' -------------------------------------------------------------------------------------------------------
# The token codes of IM: Text, Script Manager, "Token Codes", pp. 6-58 to 6-61, and the summary.
TOKEN = dict(Unknown=0, White=1, Alpha=4, Numeric=5, NewLine=6, LeftParen=16, RightParen=17, LeftBracket=18,
             RightBracket=19, LeftCurly=20, RightCurly=21, LeftEnclose=22, RightEnclose=23, Plus=24, Minus=25,
             Asterisk=26, Divide=27, PlusMinus=28, Slash=29, BackSlash=30, Less=31, Great=32, Equal=33,
             LessEqual1=35, GreatEqual1=37, NotEqual=40, Exclam=43, Tilde=44, Comma=45, Period=46, Left2Quote=47,
             Right2Quote=48, Left1Quote=49, Right1Quote=50, Quote2=51, Quote1=52, Semicolon=53, Percent=54,
             Caret=55, Underline=56, Ampersand=57, AtSign=58, Bar=59, Question=60, Pi=61, Root=62, Sigma=63,
             Integral=64, Micro=65, CapPi=66, Infinity=67, Colon=68, Hash=69, Dollar=70, NoBreakSpace=71,
             Fraction=72, IntlCurrency=73, LeftSingGuillemet=74, RightSingGuillemet=75, PerThousand=76, Ellipsis=77,
             CenterDot=78)
# Character code (Standard Roman, Table A-3) to token name, for everything that is a fixed token.
FIXED = {0x28: "LeftParen", 0x29: "RightParen", 0x5B: "LeftBracket", 0x5D: "RightBracket", 0x7B: "LeftCurly",
         0x7D: "RightCurly", 0xC7: "LeftEnclose", 0xC8: "RightEnclose", 0x2B: "Plus", 0x2D: "Minus", 0x2A: "Asterisk",
         0xD6: "Divide", 0xB1: "PlusMinus", 0x2F: "Slash", 0x5C: "BackSlash", 0x3C: "Less", 0x3E: "Great",
         0x3D: "Equal", 0xB2: "LessEqual1", 0xB3: "GreatEqual1", 0xAD: "NotEqual", 0x21: "Exclam", 0x7E: "Tilde",
         0x2C: "Comma", 0x2E: "Period", 0xD2: "Left2Quote", 0xD3: "Right2Quote", 0xD4: "Left1Quote",
         0xD5: "Right1Quote", 0x22: "Quote2", 0x27: "Quote1", 0x3B: "Semicolon", 0x25: "Percent", 0x5E: "Caret",
         0x5F: "Underline", 0x26: "Ampersand", 0x40: "AtSign", 0x7C: "Bar", 0x3F: "Question", 0xB9: "Pi",
         0xC3: "Root", 0xB7: "Sigma", 0xBA: "Integral", 0xB5: "Micro", 0xB8: "CapPi", 0xB0: "Infinity",
         0x3A: "Colon", 0x23: "Hash", 0x24: "Dollar", 0xCA: "NoBreakSpace", 0xDA: "Fraction", 0xDB: "IntlCurrency",
         0xDC: "LeftSingGuillemet", 0xDD: "RightSingGuillemet", 0xE4: "PerThousand", 0xC9: "Ellipsis",
         0xE1: "CenterDot"}
def expected_token_table():
    tok = [TOKEN["Unknown"]] * 256
    for c in LETTERS:
        tok[c] = TOKEN["Alpha"]
    for c in range(0x30, 0x3A):
        tok[c] = TOKEN["Numeric"]
    tok[0x20] = tok[0x09] = TOKEN["White"]
    tok[0x0D] = TOKEN["NewLine"]
    for c, n in FIXED.items():
        tok[c] = TOKEN[n]
    return bytes(tok)


def itl4_checks(res):
    name, attrs, d = res[("itl4", 0)]
    (flags, rtype, rnum, version, fmt, _h1, _h2, ntables, map_off, str_off, fetch_off, untok_off, parts_off, ws_off,
     _o7, _o8, _l1, _l2, _l3, untok_len, parts_len, ws_len, _l7, _l8) = struct.unpack(">H4sHHHHIH6I2I3H3H2H", d[:68])
    check("itl4 0: header: type 'itl4', ID 0 (NItl4Rec, IM: Text p. B-51)", (rtype, rnum, flags) == (b"itl4", 0, 0))
    check("itl4 0: version 1, format 0, six tables", (version, fmt, ntables) == (1, 0, 6), (version, fmt, ntables))
    check("itl4 0: tables follow the 68-byte header in order, ending the resource (p. B-52)",
          (map_off, untok_off, parts_off, ws_off) == (68, 68 + 256, 68 + 256 + untok_len, 68 + 256 + untok_len + parts_len)
          and ws_off + ws_len == len(d), (map_off, untok_off, parts_off, ws_off, len(d)))
    check("itl4 0: no token-string copy or extension-fetching routine (a 1-byte script)", (str_off, fetch_off) == (0, 0))
    tok = d[map_off:map_off + 256]
    want = expected_token_table()
    # IM: Text Figure B-12 (p. B-53): $20 is tokenWhite, $30 tokenNumeric, $41 tokenAlpha
    check("itl4 0: Figure B-12 positions", (tok[0x20], tok[0x30], tok[0x41]) == (1, 5, 4))
    for c in range(256):
        check("itl4 0: token of character $%02X" % c, tok[c] == want[c], (tok[c], want[c]))
    # untoken table: length, lastToken, one offset per token code 0..lastToken, then Pascal strings (p. B-54)
    u = d[untok_off:untok_off + untok_len]
    ulen, last = struct.unpack(">HH", u[:4])
    offs = struct.unpack(">%dH" % (last + 1), u[4:4 + 2 * (last + 1)])
    ustr = lambda t: u[offs[t] + 1:offs[t] + 1 + u[offs[t]]]
    check("itl4 0: untoken table: its length and the highest token code, tokenCenterDot = 78",
          (ulen, last) == (untok_len, 78), (ulen, last))
    check("itl4 0: untoken table: tokenColonEqual (39) is ':=' (IM: Text p. B-55)", ustr(39) == b":=", ustr(39))
    check("itl4 0: untoken table: the 2-character forms", (ustr(34), ustr(36), ustr(38), ustr(41), ustr(42)) ==
          (b"<=", b">=", b"==", b"<>", b"!="))
    for c, n in FIXED.items():
        if n not in ("NoBreakSpace",):
            check("itl4 0: untoken string of token %s is the character $%02X" % (n, c), ustr(TOKEN[n]) == bytes([c]),
                  ustr(TOKEN[n]))
    check("itl4 0: untoken table: tokenNoBreakSpace is $CA", ustr(71) == b"\xca")
    check("itl4 0: untoken table: not a fixed token (white, alpha, numeric, literals, unused) is the empty string",
          all(ustr(t) == b"" for t in (0, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)))
    check("itl4 0: untoken table: every string lies inside the table",
          all(4 + 2 * (last + 1) <= o and o + 1 + u[o] <= ulen for o in offs))
    # number parts table (p. B-55 to B-57): version, 31 wide characters indexed from 1, then four wide character arrays
    n = d[parts_off:parts_off + parts_len]
    check("itl4 0: number parts table: 2 + 31 * 2 + 4 * 22 + 20 bytes", parts_len == 2 + 62 + 88 + 20, parts_len)
    wide = lambda i: struct.unpack(">H", n[2 + 2 * (i - 1):4 + 2 * (i - 1)])[0]
    check("itl4 0: number parts: version 1", struct.unpack(">H", n[:2])[0] == 1)
    check("itl4 0: number parts: quotes, escape, separators, signs (IM: Text Tables 5-9 to 5-12, pp. 5-41 to 5-43)",
          [wide(i) for i in (1, 2, 5, 6, 3, 7, 8, 9, 10, 12, 13, 14)] ==
          [ord(c) for c in "''#0^%+-,;\\."], [hex(wide(i)) for i in (1, 2, 5, 6, 3, 7, 8, 9, 10, 12, 13, 14)])
    check("itl4 0: number parts: the leader (padding) character is the non-breaking space $CA (IM: Text p. 5-41)",
          wide(4) == 0xCA)
    check("itl4 0: number parts: nothing else is set", all(wide(i) == 0 for i in (11, 15, 16, 31)))
    arr = lambda k: struct.unpack(">11H", n[64 + 22 * k:86 + 22 * k])
    check("itl4 0: number parts: E+ and E- exponents (Table 5-12), alternate digits 0-9",
          arr(0)[:3] == (1, 0x45, 0x2B) and arr(1)[:3] == (1, 0x45, 0x2D) and arr(3) == (9,) + tuple(range(0x30, 0x3A)))
    # whitespace table (Figure B-13, p. B-58): length, count, offsets, Pascal strings
    w = d[ws_off:ws_off + ws_len]
    wl, wc = struct.unpack(">HH", w[:4])
    woffs = struct.unpack(">%dH" % wc, w[4:4 + 2 * wc])
    ents = [w[o + 1:o + 1 + w[o]] for o in woffs]
    check("itl4 0: whitespace table: blank and tab (IM: Text p. B-50)", (wl, ents) == (ws_len, [b" ", b"\t"]), (wl, ents))


def dlog_checks(res):
    # 'DLOG' format: IM Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources": boundsRect (8 bytes), procID,
    # visible + filler, goAway + filler, refCon (4), item list ID, Pascal title; the IDs are putDlgID and getDlgID (IM Files,
    # Standard File Package). The sizes are GUESS (DLOG-1 in PROVENANCE.md).
    for rid, name, bottom in ((-3999, "putDlgID", 176), (-4000, "getDlgID", 162)):
        n, _, d = res[("DLOG", rid)]
        want = struct.pack(">4hh4Bih", 0, 0, bottom, 348, 1, 1, 0, 0, 0, 0, rid) + b"\0\0"
        check("DLOG %d: name %s" % (rid, name), n == name, n)
        check("DLOG %d: %d bytes" % (rid, len(want)), len(d) == len(want), len(d))
        check("DLOG %d: rect, dBoxProc, visible, no close box, refCon 0, DITL ID %d, empty title" % (rid, rid), d == want, d.hex())


def ditl_checks(res):
    # 'DITL' format: IM Macintosh Toolbox Essentials, Dialog Manager, "Dialog Resources": the number of items minus 1, then per
    # item 4 bytes, the rectangle, the type, the length of the data and the data padded to an even length. The item numbers and
    # kinds are those of IM volume I, "The Standard File Package" (button 4, static text 8, edit text 16, user item 0; 128 disables).
    for rid, kinds in ((-3999, [4, 4, 8, 0, 132, 4, 16, 0, 0]), (-4000, [4, 128, 4, 0, 132, 4, 0, 0])):
        d = res[("DITL", rid)][2]
        at, got = 2, []
        for _ in range(struct.unpack(">h", d[:2])[0] + 1):
            got.append(d[at + 12])
            at += 14 + d[at + 13] + (d[at + 13] & 1)
        check("DITL %d: the kinds of the items" % rid, got == kinds, got)
        check("DITL %d: nothing after the last item" % rid, at == len(d), (at, len(d)))


def font_checks(res):
    # 'FOND' (IM Text, "The Font Family ('FOND') Resource": a 52-byte family record, then the association table: the number of
    # entries minus 1 and entries of size, style, resource ID) and 'NFNT' (IM Text, "The Bitmapped Font ('NFNT') Resource": 13
    # integers, the strike, the location table and the offset/width table, each of lastChar - firstChar + 3 words). The system
    # font is family 0 (IM Text, Font Manager) at 12 points (the size of the menus, IM volume I, Menu Manager). PROVENANCE.md FONT-1.
    n, _, fond = res[("FOND", 0)]
    check("FOND 0: name Ark Pixel", n == "Ark Pixel", n)
    check("FOND 0: family ID 0", struct.unpack(">h", fond[2:4])[0] == 0)
    check("FOND 0: one association, 12 points plain, NFNT 12", fond[52:] == struct.pack(">hhhh", 0, 12, 0, 12), fond[52:].hex())
    _, _, d = res[("NFNT", 12)]
    (font_type, first, last, wid_max, kern_max, n_descent, rect_w, rect_h, ow_loc, ascent, descent, leading,
     row_words) = struct.unpack(">13h", d[:26])
    count = last - first + 3
    loc_at = 26 + 2 * row_words * rect_h
    ow_at = 16 + 2 * ow_loc
    check("NFNT 12: 1 bit deep, no optional tables", (font_type >> 2) & 3 == 0 and font_type & 3 == 0, hex(font_type))
    check("NFNT 12: the font rectangle is ascent + descent high", rect_h == ascent + descent and n_descent == -descent)
    check("NFNT 12: a 16-pixel line (ascent 13, descent 3, leading 0)", (ascent, descent, leading) == (13, 3, 0),
          (ascent, descent, leading))
    check("NFNT 12: the tables follow the strike and end the resource", ow_at == loc_at + 2 * count and ow_at + 2 * count == len(d),
          (loc_at, ow_at, len(d)))
    ow = struct.unpack(">%dH" % count, d[ow_at:])
    check("NFNT 12: from $00", first == 0, first)
    # null and return take no room, the tab is a space (IM volume I, Font Manager, "Characters in a Font")
    check("NFNT 12: null, tab and return", [ow[c - first] & 0xFF for c in (0x00, 0x0D)] == [0, 0] and ow[0x09 - first] == ow[0x20 - first]
          and ow[0x09 - first] != 0xFFFF, (ow[0], ow[9], ow[13], ow[32]))
    check("NFNT 12: the command, check and diamond marks and the letters have glyphs",
          all(ow[c - first] != 0xFFFF for c in (0x11, 0x12, 0x13, 0x41, 0x61, 0x80)))
    # $14 (kAppleLogoCharCode, the Apple menu's title) and $F0 (the Apple logo's place in Mac OS Roman) draw Darling's own logo, not
    # the missing-glyph box and not the Apple logo: 11 by 11 pixels with the foot row on the baseline, advance 13, drawn one pixel in
    # from the origin (SystemFontSymbols.bdf; PROVENANCE.md FONT-1)
    logo = ["....###....",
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
    for code in (0x14, 0xF0):
        i = code - first
        left, right = struct.unpack(">2H", d[loc_at + 2 * i:loc_at + 2 * i + 4])
        picture = ["".join("#" if d[26 + y * row_words * 2 + x // 8] & (0x80 >> (x % 8)) else "." for x in range(left, right))
                   for y in range(rect_h)]
        check("NFNT 12: $%02X draws Darling's logo, advance 13" % code,
              ow[i] == 0x010D and picture == ["." * 11] * 2 + logo + ["." * 11] * 3, (hex(ow[i]), picture))
    check("NFNT 12: the offset/width table ends with -1", ow[-1] == 0xFFFF)


# --- 'snd ' -------------------------------------------------------------------------------------------------------
def snd_checks(res):
    name, attrs, d = res[("snd ", 65)]
    check("snd 65: name", name == "Darling beep", name)
    # Inside Macintosh: Sound, "Sound Resource Formats": format 1 = format, number of synthesizers, (id, init option)
    # per synthesizer, number of commands, 8 bytes per command; then the data the commands point to.
    fmt, n_synth, synth, init, n_cmds = struct.unpack(">HHHIH", d[:12])
    check("snd 65: format 1", fmt == 1, fmt)
    check("snd 65: one synthesizer, sampledSynth (5), initMono ($80)", (n_synth, synth, init) == (1, 5, 0x80), (n_synth, synth, init))
    check("snd 65: one command", n_cmds == 1, n_cmds)
    cmd, p1, p2 = struct.unpack(">HHI", d[12:20])
    check("snd 65: bufferCmd (81) with the data offset bit", cmd == 0x8000 | 81, hex(cmd))
    check("snd 65: parameter 2 is the offset of the sound header, right after the command", p2 == 20, p2)
    sample_ptr, length, rate, loop_start, loop_end, encode, base = struct.unpack(">IIIIIBB", d[20:42])
    check("snd 65: standard sound header (encode 0), data follows (samplePtr 0)", (sample_ptr, encode) == (0, 0), (sample_ptr, encode))
    check("snd 65: sample rate is rate22khz (22254.54 Hz)", rate == 0x56EE8BA3, hex(rate))
    check("snd 65: no loop", (loop_start, loop_end) == (0, 0), (loop_start, loop_end))
    check("snd 65: base frequency is middle C (60)", base == 60, base)
    data = d[42:]
    check("snd 65: length matches the samples", length == len(data), (length, len(data)))
    check("snd 65: about 0.15 s", abs(length / (rate / 65536.0) - 0.15) < 0.001, length)
    check("snd 65: the tone is not silent and swings both ways", max(data) > 160 and min(data) < 96)
    check("snd 65: it decays: the last quarter is quieter than the first",
          max(abs(b - 128) for b in data[-length // 4:]) < max(abs(b - 128) for b in data[:length // 4]))


def cdef_checks(res):
    # 'CDEF' 0: the stub of Controls.r (CDEF-1 in PROVENANCE.md): move.w #$7FFE,-(sp); _Pack0; move.l (sp)+,a0; lea 12(sp),sp; jmp (a0)
    n, _, d = res[("CDEF", 0)]
    check("CDEF 0: name", n == "standard button definition", n)
    check("CDEF 0: the stub", d == bytes.fromhex("3F3C7FFEA9E7205F4FEF000C4ED0"), d.hex())


def ldef_checks(res):
    # 'LDEF' 0: the stub of Lists.r (LDEF-1 in PROVENANCE.md): move.w #$7FFF,-(sp); _Pack0; move.l (sp)+,a0; lea 20(sp),sp; jmp (a0). The 20 bytes
    # are the parameters of a list definition procedure (IM Macintosh Toolbox Essentials, List Manager): 2 + 2 + 4 + 4 + 2 + 2 + 4.
    n, _, d = res[("LDEF", 0)]
    check("LDEF 0: name", n == "standard list definition", n)
    check("LDEF 0: the stub", d == bytes.fromhex("3F3C7FFFA9E7205F4FEF00144ED0"), d.hex())


def pack_checks(res):
    # 'PACK' (Packages.r, PACK-1): the packages of the System that Inside Macintosh names, each a single RTS
    for i in (0, 2, 3, 4, 5, 6, 7):
        _, _, d = res[("PACK", i)]
        check("PACK %d: the stub" % i, d == bytes.fromhex("4E75"), d.hex())


def mdef_checks(res):
    # 'MDEF' 0: the stub of Windows.r (MDEF-1 in PROVENANCE.md): move.w #$7FFD,-(sp); _Pack0; move.l (sp)+,a0; lea 18(sp),sp; jmp (a0). The 18
    # bytes are the parameters of a menu definition procedure.
    n, _, d = res[("MDEF", 0)]
    check("MDEF 0: name", n == "standard menu definition", n)
    check("MDEF 0: the stub", d == bytes.fromhex("3F3C7FFDA9E7205F4FEF00124ED0"), d.hex())


def wdef_checks(res):
    # 'WDEF' 0 and 1: the stubs of Windows.r (WDEF-1 in PROVENANCE.md): move.l (sp)+,a0; lea 12(sp),sp; clr.l (sp); jmp (a0). The 12 bytes are the
    # parameters of a window definition function (IM Macintosh Toolbox Essentials, Window Manager): 2 + 4 + 2 + 4.
    for rid, name in ((0, "standard window definition"), (1, "rounded-corner window definition")):
        n, _, d = res[("WDEF", rid)]
        check("WDEF %d: name" % rid, n == name, n)
        check("WDEF %d: the stub" % rid, d == bytes.fromhex("205F4FEF000C42974ED0"), d.hex())


EXPECTED = {
    "PAT#": ([0], pat_checks),
    "CURS": ([1, 2, 3, 4], curs_checks),
    "ICON": ([0, 1, 2], icon_checks),
    "KCHR": ([0], kchr_checks),
    "itl0": ([0], itl0_checks),
    "itl1": ([0], itl1_checks),
    "itl2": ([0], itl2_checks),
    "itl4": ([0], itl4_checks),
    "DLOG": ([-4000, -3999], dlog_checks),
    "DITL": ([-4000, -3999], ditl_checks),
    "CDEF": ([0], cdef_checks),
    "LDEF": ([0], ldef_checks),
    "MDEF": ([0], mdef_checks),
    "PACK": ([0, 2, 3, 4, 5, 6, 7], pack_checks),
    "WDEF": ([0, 1], wdef_checks),
    "FOND": ([0], font_checks),
    "NFNT": ([12], lambda res: None),
    "snd ": ([65], snd_checks),
}


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    with open(sys.argv[1], "rb") as f:
        res = read_fork(f.read())
    ids = {}
    for (t, i) in res:
        ids.setdefault(t, []).append(i)
    check("resource types", sorted(ids) == sorted(EXPECTED), sorted(ids))
    for t, (want, fn) in EXPECTED.items():
        check("%s ids" % t, sorted(ids.get(t, [])) == want, ids.get(t))
        if sorted(ids.get(t, [])) == want:
            fn(res)
    if failures:
        print("%d check(s) failed" % len(failures))
        return 1
    return 0


sys.exit(main())
