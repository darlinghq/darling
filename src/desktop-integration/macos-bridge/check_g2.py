#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Golden for the G2 scene: an independent Python rasteriser written from the spec below, not from g2_guest.c.
Usage (python3 -I): check_g2.py raw|png FILE SCRIPT | count SCRIPT | selftest. Stdlib only; reuses the G1 rasteriser and font.

SCRIPT is the bridge's --events file. Events are consumed in order; each is logged as "AB X Y CODE" with
AB = MV DN UP DR SC KD KU TX FO and (X, Y, CODE) as pushed: move X Y -> (X, Y, 0); down|up|drag BTN X Y -> (X, Y, BTN);
scroll DX DY -> (DX, DY, 0); key down|up CODE MODS -> (0, 0, CODE); text CHARS -> one TX per char (0, 0, ord);
focus V -> (0, 0, V); pointer X, Y are clamped to 0..255 and 0..191 first; burst N -> min(N, 64) moves (i, 0, 0), the ring holds 64 while the guest sleeps. close stops.
State: pointer (128, 96) until move, down, up or drag sets it; buttons mask, bit BTN set by down and cleared by up
(BTN < 3 only); typed text, each char of 0-9 A-Z . - : space appended while fewer than 40; count of events consumed.
Frame 256x192, final picture, in order (colours 0xAARRGGBB, G1 blend rules):
  clear 0x101418; panel rect (0,128,256,64) 0x202830; last four log lines oldest first, text scale 1 at x=4,
  y=132+10*i, 0xC0FFC0; button box rect (200,132,48,20) with R, G, B = 0xC0 when buttons bit 0, 1, 2 else 0x40;
  "T:" at (4,172) and the typed text at (16,172) 0xFFE080; "E:" at (4,182) and the count at (16,182) 0x80C0FF;
  crosshair lines (px-8,py)-(px+8,py) and (px,py-8)-(px,py+8), white when no button is down, else the box colour.
"""
import hashlib
import importlib.util
import os
import sys
import tempfile

_here = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("g1check", os.path.join(_here, "check_g1.py"))
g1 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(g1)
W, H = g1.W, g1.H
ABBR = {"move": "MV", "down": "DN", "up": "UP", "drag": "DR", "scroll": "SC", "kd": "KD", "ku": "KU", "text": "TX", "focus": "FO"}
RING = 64
TEXT_OK = set("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-: ")
SELFTEST_SCRIPT = ["move 40 30", "down 0 41 31", "drag 0 90 70", "up 0 90 70", "key down 11 0", "text HI 5", "scroll 3 -2", "down 1 200 150", "close"]
SELFTEST_SHA256 = "e45c8d21a40cc3078d1f12c61d7d1d21d0743b694e0427bf7faa4e34fc3962e8"  # pins the spec against silent edits


def cx(x):
    return min(max(x, 0), W - 1)


def cy(y):
    return min(max(y, 0), H - 1)


def parse(lines):
    """Script lines to a list of (abbr, x, y, code) in consumption order."""
    out = []
    for ln in lines:
        w = ln.split()
        if not w or w[0] == "#":
            continue
        if w[0] == "close":
            break
        if w[0] == "move":
            out.append(("MV", cx(int(w[1])), cy(int(w[2])), 0))
        elif w[0] in ("down", "up", "drag"):
            out.append((ABBR[w[0]], cx(int(w[2])), cy(int(w[3])), int(w[1])))
        elif w[0] == "scroll":
            out.append(("SC", int(w[1]), int(w[2]), 0))
        elif w[0] == "key":
            out.append(("KD" if w[1] == "down" else "KU", 0, 0, int(w[2])))
        elif w[0] == "text":
            out.extend(("TX", 0, 0, ord(c)) for c in w[1])
        elif w[0] == "focus":
            out.append(("FO", 0, 0, int(w[1])))
        elif w[0] == "burst":
            out.extend(("MV", i, 0, 0) for i in range(min(int(w[1]), RING)))
        else:
            raise SystemExit("bad script line: %r" % ln)
    return out


def render(events):
    px, py, buttons, typed, log = 128, 96, 0, "", []
    for (ab, x, y, code) in events:
        log.append("%s %d %d %d" % (ab, x, y, code))
        if ab in ("MV", "DN", "UP", "DR"):
            px, py = x, y
        if ab == "DN" and code < 3:
            buttons |= 1 << code
        if ab == "UP" and code < 3:
            buttons &= ~(1 << code)
        if ab == "TX" and len(typed) < 40 and chr(code) in TEXT_OK:
            typed += chr(code)
    im = g1.Image()
    im.rect(0, 0, W, H, 0xFF101418)
    im.rect(0, 128, 256, 64, 0xFF202830)
    for i, line in enumerate(log[-4:]):
        im.text(4, 132 + 10 * i, 1, line, 0xFFC0FFC0)
    box = 0xFF000000 | (0xC0 if buttons & 1 else 0x40) << 16 | (0xC0 if buttons & 2 else 0x40) << 8 | (0xC0 if buttons & 4 else 0x40)
    im.rect(200, 132, 48, 20, box)
    im.text(4, 172, 1, "T:", 0xFFFFE080)
    im.text(16, 172, 1, typed, 0xFFFFE080)
    im.text(4, 182, 1, "E:", 0xFF80C0FF)
    im.text(16, 182, 1, str(len(events)), 0xFF80C0FF)
    c = box if buttons & 7 else 0xFFFFFFFF
    im.line(px - 8, py, px + 8, py, c)
    im.line(px, py - 8, px, py + 8, c)
    return im.px


def selftest():
    want = render(parse(SELFTEST_SCRIPT))
    raw = g1.flat(want)
    assert hashlib.sha256(raw).hexdigest() == SELFTEST_SHA256, "the spec or the rasteriser changed: review, then update SELFTEST_SHA256"
    bad = bytearray(raw)
    bad[4 * (100 * W + 100)] ^= 1
    for data, n, label in ((raw, 0, "roundtrip"), (bytes(bad), 1, "flipped")):
        with tempfile.NamedTemporaryFile() as f:
            f.write(data)
            f.flush()
            _, _, back = g1.g0.read_raw(f.name, W, H)
        assert g1.compare(back, want, label, True) == n, "%s: want %d mismatching pixels" % (label, n)
    swapped = SELFTEST_SCRIPT[:6] + SELFTEST_SCRIPT[6:8][::-1] + SELFTEST_SCRIPT[8:]
    assert g1.compare(render(parse(swapped)), want, "order", True) > 50, "event order must change the picture"
    assert g1.compare(render(parse(SELFTEST_SCRIPT[:-2])), want, "short", True) > 50, "dropping events must change the picture"
    assert parse(["move 300 -4", "down 1 -9 500"]) == [("MV", 255, 0, 0), ("DN", 0, 191, 1)], "pointer clamp"
    assert len(parse(["burst 100"])) == 64 and len(parse(["burst 10", "close", "move 1 1"])) == 10, "burst cap and close"
    assert want[1][1] == (16, 20, 24, 255) and want[191][255] == (32, 40, 48, 255), "hand pixels: background and panel"
    assert want[140][230] == (64, 192, 64, 255), "hand pixel: button 1 down makes the box (R,G,B) = (40,C0,40)"
    assert want[150][200] == (64, 192, 64, 255), "hand pixel: crosshair centre takes the box colour"
    print("  ok: self-test (readback, one-bit flip, order and truncation change the picture, burst cap, hand pixels)")


def main():
    mode = sys.argv[1]
    if mode == "selftest":
        return selftest()
    if mode == "count":  # events the guest consumes, so frames accepted = 1 + count
        return print(len(parse(open(sys.argv[2]).read().split("\n"))))
    if mode not in ("raw", "png") or len(sys.argv) != 4:
        raise SystemExit("usage: check_g2.py raw|png FILE SCRIPT | count SCRIPT | selftest")
    want = render(parse(open(sys.argv[3]).read().split("\n")))
    gw, gh, got = g1.g0.read_png(sys.argv[2]) if mode == "png" else g1.g0.read_raw(sys.argv[2], W, H)
    if (gw, gh) != (W, H):
        raise SystemExit("size %dx%d, want %dx%d" % (gw, gh, W, H))
    bad = g1.compare(got, want, mode)
    if bad:
        raise SystemExit("%d of %d pixels differ" % (bad, W * H))
    print("  ok: %s matches the G2 scene (%d pixels)" % (mode, W * H))


if __name__ == "__main__":
    main()
