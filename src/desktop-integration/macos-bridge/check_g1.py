#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Golden for the G1a scene: an independent Python rasteriser written from the spec below, not from g1_guest.c
or dmdraw.h. Usage (python3 -I): check_g1.py raw|png FILE [frame1] | glyphs FILE | emit FILE | selftest. Stdlib only.

Frame 256x192, pixels are premultiplied ARGB, written here as (R, G, B, A). Blend of a source with alpha sa
over a destination, per channel including A: min(255, s + (d * (255 - sa) + 127) // 255); sa = 255 replaces.
Anything outside the frame is skipped. Operations, in order (colours are 0xAARRGGBB):
  frame 1: clear 0xFF202428
    rects (x, y, w, h): (16,16,96,64) 0xFFC03030; (64,48,96,64) 0xFF3050C0; (40,32,80,64) 0x80804000
    filled circles (cx, cy, r): (192,64,40) 0xFF20A040; (210,84,24) 0x80004080
    lines, both ends drawn: (8,100)-(120,100) and (8,104)-(8,180) and (16,108)-(80,172) 0xFFFFFFFF;
      (90,116)-(250,131) 0xFFFFFF00; (100,120)-(112,180) 0xFF00FFFF; (250,186)-(130,150) 0xFFFF00FF;
      (120,184)-(76,140) 0xFFFF8000
    outline rect (0,0,256,192), one pixel wide, 0xFFFFD000
    text "DARLING G1 0123" 0xFFFFFFFF at (8,5) scale 1 and at (8,120) scale 2; scale 1 at (8,179)
      "0123456789 ABCDEFGHIJKLM" and at (154,179) "NOPQRSTUVWXYZ.-:" (every glyph of the font appears)
  frame 2 (declared dirty rects (60,160,130,14) and (200,172,23,7)): text "G1 DIRTY 42" 0xFF80FF80 at (60,160)
    scale 2; text "DONE" 0xFFFF8080 at (200,172) scale 1
  frame 3 (declares only (1,1,1,1)): the guest paints (100,30,16,16) 0xFF00FF00, which must NOT show.
Line rule: dx, dy = |x1-x0|, |y1-y0|; if dx >= dy then for i in 0..dx the pixel is (x0 + sx*i, y0 + sy*r) with
  r = (2*i*dy + dx) // (2*dx), else the same with the axes swapped; sx, sy are the signs of the direction.
Circle rule (midpoint): start x=r, y=0, e=1-r; while x >= y: mark the eight symmetric points of (x, y); y += 1;
  if e < 0: e += 2y+1 else x -= 1 and e += 2(y-x+1). Each row of the disc is filled between its leftmost and
  rightmost marked point. r = 0 marks the centre only.
Text: glyph cell 5x7 font pixels, advance 6; each font pixel is a scale x scale block; space draws nothing.
"""
import hashlib
import importlib.util
import os
import sys
import tempfile

W, H = 256, 192
GOLDEN_SHA256 = "211c62dbea52b4387f5ccca04d64de6c749a1d6ea5686695dca9545e4167a593"  # of the raw BGRA bytes of the final image; pins the spec against silent edits

_spec = importlib.util.spec_from_file_location("g0check", os.path.join(os.path.dirname(os.path.abspath(__file__)), "check.py"))
g0 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(g0)  # reuse the PNG and raw readers; check.py only runs main() as a script

ART = {  # '#' is a lit font pixel
    "D": "####. #...# #...# #...# #...# #...# ####.",
    "A": ".###. #...# #...# ##### #...# #...# #...#",
    "R": "####. #...# #...# ####. #.#.. #..#. #...#",
    "L": "#.... #.... #.... #.... #.... #.... #####",
    "I": ".###. ..#.. ..#.. ..#.. ..#.. ..#.. .###.",
    "N": "#...# ##..# #.#.# #..## #...# #...# #...#",
    "G": ".###. #...# #.... #.### #...# #...# .####",
    "1": "..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.",
    "0": ".###. #...# #..## #.#.# ##..# #...# .###.",
    "2": ".###. #...# ....# ...#. ..#.. .#... #####",
    "3": "####. ....# ....# .###. ....# ....# ####.",
    "4": "...#. ..##. .#.#. #..#. ##### ...#. ...#.",
    "Y": "#...# #...# .#.#. ..#.. ..#.. ..#.. ..#..",
    "T": "##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..",
    "E": "##### #.... #.... ####. #.... #.... #####",
    "O": ".###. #...# #...# #...# #...# #...# .###.",
    "B": "####. #...# #...# ####. #...# #...# ####.",
    "C": ".###. #...# #.... #.... #.... #...# .###.",
    "F": "##### #.... #.... ####. #.... #.... #....",
    "H": "#...# #...# #...# ##### #...# #...# #...#",
    "J": "..### ...#. ...#. ...#. ...#. #..#. .##..",
    "K": "#...# #..#. #.#.. ##... #.#.. #..#. #...#",
    "M": "#...# ##.## #.#.# #.#.# #...# #...# #...#",
    "P": "####. #...# #...# ####. #.... #.... #....",
    "Q": ".###. #...# #...# #...# #.#.# #..#. .##.#",
    "S": ".#### #.... #.... .###. ....# ....# ####.",
    "U": "#...# #...# #...# #...# #...# #...# .###.",
    "V": "#...# #...# #...# #...# #...# .#.#. ..#..",
    "W": "#...# #...# #...# #.#.# #.#.# ##.## #...#",
    "X": "#...# #...# .#.#. ..#.. .#.#. #...# #...#",
    "Z": "##### ....# ...#. ..#.. .#... #.... #####",
    "5": "##### #.... ####. ....# ....# #...# .###.",
    "6": "..##. .#... #.... ####. #...# #...# .###.",
    "7": "##### ....# ...#. ..#.. .#... .#... .#...",
    "8": ".###. #...# #...# .###. #...# #...# .###.",
    "9": ".###. #...# #...# .#### ....# ...#. .##..",
    ".": "..... ..... ..... ..... ..... .##.. .##..",
    "-": "..... ..... ..... ##### ..... ..... .....",
    ":": "..... .##.. .##.. ..... .##.. .##.. .....",
}


class Image:
    def __init__(self):
        self.px = [[(0, 0, 0, 0)] * W for _ in range(H)]

    def put(self, x, y, c):
        if not (0 <= x < W and 0 <= y < H):
            return
        a, r, g, b = (c >> 24) & 255, (c >> 16) & 255, (c >> 8) & 255, c & 255
        if a == 255:
            self.px[y][x] = (r, g, b, 255)
            return
        d = self.px[y][x]
        s = (r, g, b, a)
        self.px[y][x] = tuple(min(255, s[i] + (d[i] * (255 - a) + 127) // 255) for i in range(4))

    def rect(self, x, y, w, h, c):
        for j in range(h):
            for i in range(w):
                self.put(x + i, y + j, c)

    def line(self, x0, y0, x1, y1, c):
        dx, dy = abs(x1 - x0), abs(y1 - y0)
        sx, sy = (1 if x1 >= x0 else -1), (1 if y1 >= y0 else -1)
        for pts in line_points(dx, dy):
            self.put(x0 + sx * pts[0], y0 + sy * pts[1], c)

    def circle(self, cx, cy, r, c):
        rows = {}
        for (px, py) in circle_marks(r):
            lo, hi = rows.get(py, (px, px))
            rows[py] = (min(lo, px), max(hi, px))
        for py, (lo, hi) in rows.items():
            for x in range(lo, hi + 1):
                self.put(cx + x, cy + py, c)

    def text(self, x, y, scale, s, c):
        for n, ch in enumerate(s):
            if ch == " ":
                continue
            rows = ART[ch].split()
            for row in range(7):
                for col in range(5):
                    if rows[row][col] == "#":
                        self.rect(x + (6 * n + col) * scale, y + row * scale, scale, scale, c)


def line_points(dx, dy):
    """Offsets (along x, along y) from the start for a line with |dx|, |dy| and positive directions."""
    if dx >= dy:
        return [(i, (2 * i * dy + dx) // (2 * dx) if dx else 0) for i in range(dx + 1)]
    return [((2 * i * dx + dy) // (2 * dy), i) for i in range(dy + 1)]


def circle_marks(r):
    out = set()
    x, y, e = r, 0, 1 - r
    while x >= y:
        for a, b in ((x, y), (y, x)):
            for sa in (a, -a):
                for sb in (b, -b):
                    out.add((sa, sb))
        y += 1
        if e < 0:
            e += 2 * y + 1
        else:
            x -= 1
            e += 2 * (y - x + 1)
    return out


def frame1():
    im = Image()
    im.rect(0, 0, W, H, 0xFF202428)
    im.rect(16, 16, 96, 64, 0xFFC03030)
    im.rect(64, 48, 96, 64, 0xFF3050C0)
    im.rect(40, 32, 80, 64, 0x80804000)
    im.circle(192, 64, 40, 0xFF20A040)
    im.circle(210, 84, 24, 0x80004080)
    for l in ((8, 100, 120, 100), (8, 104, 8, 180), (16, 108, 80, 172)):
        im.line(*l, 0xFFFFFFFF)
    im.line(90, 116, 250, 131, 0xFFFFFF00)
    im.line(100, 120, 112, 180, 0xFF00FFFF)
    im.line(250, 186, 130, 150, 0xFFFF00FF)
    im.line(120, 184, 76, 140, 0xFFFF8000)
    im.rect(0, 0, W, 1, 0xFFFFD000)
    im.rect(0, H - 1, W, 1, 0xFFFFD000)
    im.rect(0, 1, 1, H - 2, 0xFFFFD000)
    im.rect(W - 1, 1, 1, H - 2, 0xFFFFD000)
    im.text(8, 5, 1, "DARLING G1 0123", 0xFFFFFFFF)
    im.text(8, 120, 2, "DARLING G1 0123", 0xFFFFFFFF)
    im.text(8, 179, 1, "0123456789 ABCDEFGHIJKLM", 0xFFFFFFFF)
    im.text(154, 179, 1, "NOPQRSTUVWXYZ.-:", 0xFFFFFFFF)
    return im


def expected():
    im = frame1()
    im.text(60, 160, 2, "G1 DIRTY 42", 0xFF80FF80)
    im.text(200, 172, 1, "DONE", 0xFFFF8080)
    return im.px


def flat(px):
    return bytes(v for row in px for (r, g, b, a) in row for v in (b, g, r, a))


def compare(got, want, label, quiet=False):
    bad = 0
    for y in range(H):
        for x in range(W):
            if got[y][x] != want[y][x]:
                if bad < 5 and not quiet:
                    print("%s mismatch at (%d,%d): got RGBA %s want %s" % (label, x, y, got[y][x], want[y][x]))
                bad += 1
    return bad


GLYPH_ORDER = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-:"


def glyph_check(path):
    """dmdraw_test glyphs prints one line per glyph in GLYPH_ORDER: 7 rows of '#' and '.', space separated."""
    lines = open(path).read().split("\n")[:-1]
    assert len(ART) == len(GLYPH_ORDER) == len(lines) == 39, "need all 39 glyphs"
    for ch, line in zip(GLYPH_ORDER, lines):
        if ART[ch] != line:
            raise SystemExit("glyph %r: C table %r, golden %r" % (ch, line, ART[ch]))
    print("  ok: all 39 glyphs of dmdraw.h equal the golden's table")


def selftest():
    want = expected()
    raw = flat(want)
    assert hashlib.sha256(raw).hexdigest() == GOLDEN_SHA256, "the scene changed: review the spec, then update GOLDEN_SHA256"
    bad = bytearray(raw)
    bad[4 * (50 * W + 60)] ^= 1  # one bit in the first channel of one pixel
    for data, n, label in ((raw, 0, "roundtrip"), (bytes(bad), 1, "flipped")):
        with tempfile.NamedTemporaryFile() as f:
            f.write(data)
            f.flush()
            _, _, back = g0.read_raw(f.name, W, H)
        assert compare(back, want, label, True) == n, "%s: want %d mismatching pixels" % (label, n)
    g0pat = [[g0.pattern(x, y, W, H) for x in range(W)] for y in range(H)]
    assert compare(g0pat, want, "g0", True) > 1000, "the G0 pattern must not match the G1 scene"
    assert frame1().px != want and compare(frame1().px, want, "f2", True) > 100, "frame 2 text must change pixels"
    for (x, y), v in {(60, 40): (224, 88, 24, 255), (0, 0): (255, 208, 0, 255), (250, 100): (32, 36, 40, 255)}.items():
        assert want[y][x] == v, "hand-computed pixel (%d,%d): %s != %s" % (x, y, want[y][x], v)
    for dx in range(0, 25):  # the closed-form line rule equals the textbook error-term loop
        for dy in range(0, 25):
            x, y, err, ref = 0, 0, dx - dy, [(0, 0)]
            while (x, y) != (dx, dy):
                e2 = 2 * err
                if e2 >= -dy:
                    err -= dy
                    x += 1
                if e2 <= dx:
                    err += dx
                    y += 1
                ref.append((x, y))
            assert ref == line_points(dx, dy), "line rule differs from Bresenham for dx=%d dy=%d" % (dx, dy)
    print("  ok: self-test (readback, one-bit flip, G0 pattern rejected, frame 2 non-vacuous, hand pixels, line rule)")


def main():
    mode = sys.argv[1]
    if mode == "selftest":
        return selftest()
    if mode == "glyphs":
        return glyph_check(sys.argv[2])
    if mode == "emit":
        open(sys.argv[2], "wb").write(flat(expected()))
        return
    if mode == "png":
        gw, gh, got = g0.read_png(sys.argv[2])
    elif mode == "raw":
        gw, gh, got = g0.read_raw(sys.argv[2], W, H)
    else:
        raise SystemExit("usage: check_g1.py raw|png FILE [frame1] | glyphs FILE | emit FILE | selftest")
    if (gw, gh) != (W, H):
        raise SystemExit("size %dx%d, want %dx%d" % (gw, gh, W, H))
    bad = compare(got, frame1().px if sys.argv[3:] == ["frame1"] else expected(), mode)
    if bad:
        raise SystemExit("%d of %d pixels differ" % (bad, W * H))
    print("  ok: %s matches the G1a scene (%d pixels)" % (mode, W * H))


if __name__ == "__main__":
    main()
