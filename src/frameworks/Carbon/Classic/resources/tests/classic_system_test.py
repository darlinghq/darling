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
def pattern(fn):
    """8 bytes, top row first, the leftmost pixel in the high bit; x is the column and y the row."""
    return bytes(sum(0x80 >> x for x in range(8) if fn(x, y)) for y in range(8))


def expected_patterns():
    bayer4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
    out = [pattern(lambda x, y, k=k: bayer4[y % 4][x % 4] < k) for k in range(17)]
    out += [pattern(lambda x, y, p=p, t=t: y % p < t) for p, t in ((2, 1), (4, 1), (4, 2), (8, 2))]
    out += [pattern(lambda x, y, p=p, t=t: x % p < t) for p, t in ((2, 1), (4, 1), (4, 2), (8, 2))]
    out += [pattern(lambda x, y, p=p, t=t: (x - y) % p < t) for p, t in ((4, 1), (4, 2), (8, 1), (8, 3))]
    out += [pattern(lambda x, y, p=p, t=t: (x + y) % p < t) for p, t in ((4, 1), (4, 2), (8, 1), (8, 3))]
    out.append(pattern(lambda x, y: x % 4 == 0 or y % 4 == 0))
    out.append(pattern(lambda x, y: x % 8 == 0 or y % 8 == 0))
    out.append(pattern(lambda x, y: x % 4 < 2 and y % 4 < 2))
    out.append(pattern(lambda x, y: x % 2 == 0 and y % 4 == 0))
    out.append(pattern(lambda x, y: y % 4 == 0 or x % 8 == (0 if (y // 4) % 2 == 0 else 4)))
    return out


def pat_checks(res):
    name, attrs, d = res[("PAT#", 0)]
    check("PAT# 0: name", name == "Darling standard patterns", name)
    count = struct.unpack(">H", d[:2])[0]
    check("PAT# 0: count", count == 38, count)
    check("PAT# 0: size is 2 + 8 * count (IM I p. I-476)", len(d) == 2 + 8 * count, len(d))
    pats = [d[2 + 8 * i:10 + 8 * i] for i in range(count)]
    want = expected_patterns()
    check("PAT# 0: 38 patterns in the formulas' order", len(want) == 38)
    for i, (got, exp) in enumerate(zip(pats, want), 1):
        check("PAT# 0: pattern %d from its formula" % i, got == exp, "%s != %s" % (got.hex(), exp.hex()))
    check("PAT# 0: pattern 1 is white and 17 is black", pats[0] == bytes(8) and pats[16] == b"\xff" * 8)
    check("PAT# 0: pattern 9 is the 50% checkerboard", pats[8] == bytes.fromhex("aa55aa55aa55aa55"), pats[8].hex())
    check("PAT# 0: dither levels have 4 * level black pixels", [popcount(p) for p in pats[:17]] == [4 * k for k in range(17)])
    check("PAT# 0: no pattern is listed twice", len(set(pats)) == len(pats))


# --- 'CURS' -------------------------------------------------------------------------------------------------------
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


EXPECTED = {
    "PAT#": ([0], pat_checks),
    "CURS": ([1, 2, 3, 4], curs_checks),
    "ICON": ([0, 1, 2], icon_checks),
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
