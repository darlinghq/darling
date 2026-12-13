#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare a bridge output against the expected test pattern, computed here from the spec in the plan,
not from writer.c. Usage (python3 -I): check.py png|raw FILE WIDTH HEIGHT. Stdlib only."""
import struct
import sys
import zlib


def pattern(x, y, w, h):
    """(R, G, B, A) premultiplied."""
    if x == 0 or y == 0 or x == w - 1 or y == h - 1:
        return (255, 255, 0, 255)
    if y < h // 2:
        return (x * 255 // (w - 1), y * 255 // (h // 2 - 1), 128, 255)
    if x < w // 2:
        return (200, 30, 30, 255) if ((x // 8 + y // 8) & 1) else (30, 30, 200, 255)
    return (128, 64, 0, 128)


def expected(w, h):
    px = [[pattern(x, y, w, h) for x in range(w)] for y in range(h)]
    for y in range(20, 36):  # the declared dirty rect of frame 2; the undeclared frame-3 change must not show
        for x in range(20, 36):
            px[y][x] = (255, 0, 255, 255)
    for y in range(h - 4, h):  # frame 2's rect flush to the bottom-right corner, over the border
        for x in range(w - 4, w):
            px[y][x] = (0x12, 0x34, 0x56, 255)
    return px


def read_png(path):
    d = open(path, "rb").read()
    if d[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("not a PNG")
    pos, idat, ihdr = 8, b"", None
    while pos < len(d):
        n, typ = struct.unpack(">I4s", d[pos:pos + 8])
        body = d[pos + 8:pos + 8 + n]
        if typ == b"IHDR":
            ihdr = struct.unpack(">IIBBBBB", body)
        elif typ == b"IDAT":
            idat += body
        pos += 12 + n
    w, h, depth, ctype, _, _, inter = ihdr
    if depth != 8 or ctype != 6 or inter != 0:
        raise SystemExit("unsupported PNG (need 8-bit RGBA, no interlace): %r" % (ihdr,))
    raw, bpp, stride = zlib.decompress(idat), 4, w * 4
    rows, prev = [], bytearray(stride)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 255
            elif f != 0:
                raise SystemExit("bad PNG filter %d" % f)
        rows.append(line)
        prev = line
    # PNG holds straight alpha: premultiply back to compare with the premultiplied expectation
    px = [[tuple(r[4 * x:4 * x + 3]) + (r[4 * x + 3],) for x in range(w)] for r in rows]
    px = [[((c[0] * c[3] + 127) // 255, (c[1] * c[3] + 127) // 255, (c[2] * c[3] + 127) // 255, c[3]) for c in row] for row in px]
    return w, h, px


def read_raw(path, w, h):
    d = open(path, "rb").read()
    if len(d) != w * h * 4:
        raise SystemExit("raw dump is %d bytes, want %d" % (len(d), w * h * 4))
    return w, h, [[(d[4 * (y * w + x) + 2], d[4 * (y * w + x) + 1], d[4 * (y * w + x)], d[4 * (y * w + x) + 3]) for x in range(w)] for y in range(h)]


def main():
    kind, path, w, h = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
    gw, gh, got = read_png(path) if kind == "png" else read_raw(path, w, h)
    if (gw, gh) != (w, h):
        raise SystemExit("size %dx%d, want %dx%d" % (gw, gh, w, h))
    want, bad = expected(w, h), 0
    for y in range(h):
        for x in range(w):
            e, g = want[y][x], got[y][x]
            tol = 0 if (kind == "raw" or e[3] == 255) else 2
            if e[3] != g[3] or any(abs(e[i] - g[i]) > tol for i in range(3)):
                if bad < 5:
                    print("mismatch at (%d,%d): got RGBA %s want %s" % (x, y, g, e))
                bad += 1
    if bad:
        raise SystemExit("%d of %d pixels differ" % (bad, w * h))
    print("  ok: %s %dx%d matches the expected pattern (%d pixels)" % (kind, w, h, w * h))


if __name__ == "__main__":
    main()
