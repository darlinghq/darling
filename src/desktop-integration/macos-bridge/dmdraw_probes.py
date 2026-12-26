#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation probes for dmdraw.h: each edit, made in a scratch copy, must make dmdraw_test fail or time out.
Usage (python3 -I): dmdraw_probes.py SRC_DIR OUT_DIR. Nothing in SRC_DIR is changed."""
import os
import shutil
import subprocess
import sys

MUTANTS = [
    ("circle-body-removed", "\t\tdm_span(f, cx, cy + y, x, argb);\n", "\t\t(void)0;\n"),
    ("circle-centre-row-twice", "\t\tif (y) dm_span(f, cx, cy - y, x, argb);", "\t\tdm_span(f, cx, cy - y, x, argb);"),
    ("line-dx-plus-one", "int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1,", "int32_t dx = x1 > x0 ? x1 - x0 + 1 : x0 - x1,"),
    ("blend-rounding-126", "* inv + 127u)", "* inv + 126u)"),
    ("blend-rounding-128", "* inv + 127u)", "* inv + 128u)"),
    ("blend-no-rounding", "(d >> sh) & 255u) * inv + 127u)", "(d >> sh) & 255u) * inv + 0u)"),
    ("blend-no-clamp", "(c > 255u ? 255u : c)", "c"),
    ("clip-y-missing", "if ((uint32_t)x >= f->w || (uint32_t)y >= f->h) return;", "if ((uint32_t)x >= f->w) return;"),
    ("glyph-1-bit-flipped", "{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}", "{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01100}"),
    ("text-scale-x-ignored", "x + col * sc, (int64_t)y + row * sc, sc, sc", "x + col, (int64_t)y + row * sc, sc, sc"),
    ("text-unknown-skipped", "if (g < 0 ||", "if (g >= 0 &&"),
    ("text-advance-5", "x += 6 * sc", "x += 5 * sc"),
    ("circle-r0-draws-nothing", "if (r < 0 || r > DM_LIMIT) return;", "if (r <= 0 || r > DM_LIMIT) return;"),
    ("circle-no-radius-limit", "if (r < 0 || r > DM_LIMIT) return;", "if (r < 0) return;"),
    ("alpha-0-opaque", "if (inv == 0) { dm_wr32(p, s); return; }", "if (inv == 0 || inv == 255) { dm_wr32(p, s); return; }"),
    ("clear-last-row", "for (uint32_t y = 0; y < f->h; y++)\n\t\tfor (uint32_t x = 0; x < f->w; x++) dm_wr32(&f->px", "for (uint32_t y = 0; y + 1 < f->h; y++)\n\t\tfor (uint32_t x = 0; x < f->w; x++) dm_wr32(&f->px"),
    ("clear-last-col", "for (uint32_t x = 0; x < f->w; x++) dm_wr32(&f->px[y * f->stride + x], argb);", "for (uint32_t x = 0; x + 1 < f->w; x++) dm_wr32(&f->px[y * f->stride + x], argb);"),
    ("put-uses-width", "(uint32_t)y * f->stride + (uint32_t)x", "(uint32_t)y * f->w + (uint32_t)x"),
    ("put-x-unclipped", "if ((uint32_t)x >= f->w || (uint32_t)y >= f->h) return;", "if ((uint32_t)y >= f->h) return;"),
    ("rect-negative-size", "for (int64_t j = y; j < y1; j++)", "for (int64_t j = y; j != y1; j++)"),
    ("rect-no-right-clamp", "if (x1 > (int64_t)f->w) x1 = f->w;", ""),
    ("rect-no-left-clamp", "if (x < 0) x = 0;", ""),
    ("line-no-limit", "if (x0 < -DM_LIMIT || x0 > DM_LIMIT || x1 < -DM_LIMIT || x1 > DM_LIMIT) return;", ""),
    ("text-scale-0-as-1", "if (scale <= 0) return;", "if (scale <= 0) sc = 1;"),
    ("text-no-lowercase", "if (c >= 'a' && c <= 'z') c -= 'a' - 'A';", ""),
    ("glyph-dot-bit", "0b00000, 0b01100, 0b01100}, /* . */", "0b00000, 0b01100, 0b01110}, /* . */"),
    ("outline-corner-twice", "dm_rect64(f, x, (int64_t)y + 1, 1, h - 2, argb);", "dm_rect64(f, x, y, 1, h, argb);"),
]


def main():
    src, out = sys.argv[1:3]
    header = open(os.path.join(src, "dmdraw.h")).read()
    survived = 0
    for name, old, new in MUTANTS:
        if header.count(old) != 1:
            sys.exit("stale probe %s: pattern occurs %d times" % (name, header.count(old)))
        d = os.path.join(out, name)
        os.makedirs(d, exist_ok=True)
        open(os.path.join(d, "dmdraw.h"), "w").write(header.replace(old, new))
        shutil.copy(os.path.join(src, "dmdraw_test.c"), d)
        cc = ["clang", "-O1", "-Wall", "-Wextra", "-fsanitize=address,undefined", "dmdraw_test.c", "-o", "t"]
        if subprocess.run(cc, cwd=d).returncode != 0:
            sys.exit("mutant %s does not build" % name)
        r = subprocess.run(["./t"], cwd=d, capture_output=True)
        if r.returncode == 0:
            print("  SURVIVED: " + name)
            survived += 1
        else:
            print("  killed: " + name)
    sys.exit(1 if survived else 0)


main()
