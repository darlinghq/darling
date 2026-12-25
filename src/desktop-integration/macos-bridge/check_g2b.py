#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Golden for the G2b resize/scale scene: independent Python rasteriser written from the spec below.
Usage (python3 -I): check_g2b.py verify SNAP_DIR SCRIPT INIT_W INIT_H INIT_SCALE | selftest. Stdlib only.

Initial state: frame size (INIT_W, INIT_H), scale INIT_SCALE, pointer (INIT_W // 2, INIT_H // 2),
nev = 0, typed = "".
SCRIPT commands:
  move X Y           -> clamp (X, Y) to [0, W-1] x [0, H-1], update pointer, nev += 1
  down|up|drag B X Y -> clamp (X, Y) to [0, W-1] x [0, H-1], update pointer, nev += 1
  resize W H [SCALE] -> update W, H, and scale (if given), clamp pointer into [0, W-1] x [0, H-1], nev += 1
  text WORD          -> for each char in WORD: append if in 0-9 A-Z . - : space and len < 24; nev += 1
  snap TAG           -> verify DIR/TAG.meta ("W H SCALE"), DIR/TAG.raw, and DIR/TAG.png against the rendered scene
  close              -> stop
Scene (0xAARRGGBB, G1 blend rules):
  clear 0xFF101820; 1px outline BORDER 0xFFFFFFFF at (0,0,W,H);
  scale bar rect at (4, 4, scale // 2, 8) 0xFFFFB020;
  bottom panel rect at (1, H - 33, W - 2, 32) 0xFF202C38;
  scale-1 text at (4, H - 31) "<W> <H> <SCALE>" 0xFF80E0FF;
  scale-1 text at (4, H - 21) "E:<nev>" 0xFF80FFC0;
  scale-1 text at (4, H - 11) "T:<typed>" 0xFFFFE080;
  crosshair lines (mx-6,my)-(mx+6,my) and (mx,my-6)-(mx,my+6) in 0xFFFFFFFF.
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

TEXT_OK = set("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.-: ")
SELFTEST_SHA256 = None  # checked via roundtrip + flip + hand-computed pixels below


def render(w, h, scale, mx, my, nev, typed):
    g1.W, g1.H = w, h
    im = g1.Image()
    im.rect(0, 0, w, h, 0xFF101820)
    im.rect(0, 0, w, 1, 0xFFFFFFFF)
    im.rect(0, h - 1, w, 1, 0xFFFFFFFF)
    im.rect(0, 1, 1, h - 2, 0xFFFFFFFF)
    im.rect(w - 1, 1, 1, h - 2, 0xFFFFFFFF)
    im.rect(4, 4, scale // 2, 8, 0xFFFFB020)
    im.rect(1, h - 33, w - 2, 32, 0xFF202C38)
    im.text(4, h - 31, 1, "%d %d %d" % (w, h, scale), 0xFF80E0FF)
    im.text(4, h - 21, 1, "E:%d" % nev, 0xFF80FFC0)
    im.text(4, h - 11, 1, "T:%s" % typed, 0xFFFFE080)
    im.line(mx - 6, my, mx + 6, my, 0xFFFFFFFF)
    im.line(mx, my - 6, mx, my + 6, 0xFFFFFFFF)
    return im.px


def snapshots(lines, init_w, init_h, init_scale):
    w, h, scale = init_w, init_h, init_scale
    mx, my, nev, typed = w // 2, h // 2, 0, ""
    out = []
    for ln in lines:
        toks = ln.split()
        if not toks or toks[0].startswith("#"):
            continue
        op = toks[0]
        if op == "close":
            break
        if op == "snap":
            out.append((toks[1], w, h, scale, render(w, h, scale, mx, my, nev, typed)))
        elif op == "move":
            mx = min(max(int(toks[1]), 0), w - 1)
            my = min(max(int(toks[2]), 0), h - 1)
            nev += 1
        elif op in ("down", "up", "drag"):
            mx = min(max(int(toks[2]), 0), w - 1)
            my = min(max(int(toks[3]), 0), h - 1)
            nev += 1
        elif op == "resize":
            w, h = int(toks[1]), int(toks[2])
            if len(toks) > 3:
                scale = int(toks[3])
            mx = min(max(mx, 0), w - 1)
            my = min(max(my, 0), h - 1)
            nev += 1
        elif op == "text":
            for ch in toks[1]:
                if len(typed) < 24 and ch in TEXT_OK:
                    typed += ch
                nev += 1
        else:
            raise SystemExit("bad script line: %r" % ln)
    return out


def verify_dir(snap_dir, script_path, init_w, init_h, init_scale):
    snaps = snapshots(open(script_path).read().splitlines(), init_w, init_h, init_scale)
    if not snaps:
        raise SystemExit("no snapshots in script")
    for tag, w, h, scale, want in snaps:
        meta = open(os.path.join(snap_dir, tag + ".meta")).read().strip()
        want_meta = "%d %d %d" % (w, h, scale)
        if meta != want_meta:
            raise SystemExit("snap %s meta %r != want %r" % (tag, meta, want_meta))
        g1.W, g1.H = w, h
        rw, rh, got_raw = g1.g0.read_raw(os.path.join(snap_dir, tag + ".raw"), w, h)
        if (rw, rh) != (w, h):
            raise SystemExit("snap %s raw size %dx%d != %dx%d" % (tag, rw, rh, w, h))
        bad = g1.compare(got_raw, want, "snap %s raw" % tag)
        if bad:
            raise SystemExit("snap %s raw: %d of %d pixels differ" % (tag, bad, w * h))
        pw, ph, got_png = g1.g0.read_png(os.path.join(snap_dir, tag + ".png"))
        if (pw, ph) != (w, h):
            raise SystemExit("snap %s png size %dx%d != %dx%d" % (tag, pw, ph, w, h))
        bad = g1.compare(got_png, want, "snap %s png" % tag)
        if bad:
            raise SystemExit("snap %s png: %d of %d pixels differ" % (tag, bad, w * h))
    print("  ok: %d snapshots match golden (.meta, .raw, .png)" % len(snaps))


def selftest():
    lines = ["snap s0", "move 300 200", "snap s0c", "resize 320 240 200", "move 300 200", "snap s1", "text HI150", "snap s2", "close"]
    snaps = snapshots(lines, 256, 192, 100)
    assert len(snaps) == 4
    s0, s0c, s1, s2 = snaps
    assert (s0[1], s0[2], s0[3]) == (256, 192, 100) and (s1[1], s1[2], s1[3]) == (320, 240, 200)
    assert s0[4][4][4] == (255, 176, 32, 255) and s0[4][4][54] == (16, 24, 32, 255), "scale 100 bar width must be 50px"
    assert s1[4][4][103] == (255, 176, 32, 255) and s1[4][4][104] == (16, 24, 32, 255), "scale 200 bar width must be 100px"
    assert s0c[4][191][255] == (255, 255, 255, 255), "clamped crosshair"
    assert s1[4][200][300] == (255, 255, 255, 255), "expanded crosshair"
    assert s0[4] != s0c[4] and s1[4] != s2[4]
    g1.W, g1.H = s2[1], s2[2]
    raw = g1.flat(s2[4])
    bad = bytearray(raw)
    bad[4 * (10 * 320 + 20)] ^= 1
    with tempfile.NamedTemporaryFile() as f:
        f.write(bytes(bad))
        f.flush()
        _, _, back = g1.g0.read_raw(f.name, 320, 240)
    assert g1.compare(back, s2[4], "flip", True) == 1
    _ = hashlib.sha256(raw).hexdigest()
    print("  ok: g2b golden self-test (multi-size, scale bar, clamp, expansion, 1-bit flip)")


def main():
    mode = sys.argv[1]
    if mode == "selftest":
        return selftest()
    if mode == "verify" and len(sys.argv) == 7:
        return verify_dir(sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6]))
    raise SystemExit("usage: check_g2b.py verify SNAP_DIR SCRIPT INIT_W INIT_H INIT_SCALE | selftest")


if __name__ == "__main__":
    main()
