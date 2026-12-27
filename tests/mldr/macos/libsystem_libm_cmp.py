# SPDX-License-Identifier: GPL-3.0-only
# libsystem_libm_cmp.py A B: compares two output files of libsystem_libm.c row by row. A NaN must meet a NaN, and an infinity or a zero
# (signed) must meet exactly the same bits: inf against DBL_MAX or -0 against +0 is a mismatch. Two finite values must lie within the
# ULP bound of their function: 0 for fmod and modf, BOUND below for the rest, DEFAULT for any other. Prints the worst ULP seen per
# function; exit 1 on any mismatch. The exp10_exact rows are judged against 10^n itself, the second file only.
import struct, sys

BOUND = {"fmod": 0, "modf": 0, "tan": 3}
DEFAULT = 2

def parse(path):
    rows = []
    for line in open(path):
        left, _, right = line.partition(" = ")
        f = left.split()
        if not f or not right: continue
        rows.append((f[0], tuple(f[1:]), tuple(right.split())))
    return rows

def key(width, h):
    v, sign = int(h, 16), 1 << (width - 1)
    return -(v & (sign - 1)) if v & sign else v

def kind(width, h):
    v, mant, expo = int(h, 16), (1 << (52 if width == 64 else 23)) - 1, (0x7ff if width == 64 else 0xff)
    e = (v >> (52 if width == 64 else 23)) & expo
    if e == expo: return "nan" if v & mant else "inf"
    return "zero" if v & ((1 << (width - 1)) - 1) == 0 else "finite"

a_rows, b_rows = parse(sys.argv[1]), parse(sys.argv[2])
if len(a_rows) != len(b_rows) or len(a_rows) < 3000:
    print("FAIL: %d and %d rows" % (len(a_rows), len(b_rows))); sys.exit(1)
worst, bad = {}, 0
for a_row, b_row in zip(a_rows, b_rows):
    if a_row[0] != b_row[0] or a_row[1] != b_row[1]:
        print("FAIL: row mismatch", a_row, b_row); sys.exit(1)
    name = a_row[0]
    width = 32 if name in ("expf", "tanhf") else 64
    for a, b in zip(a_row[2], b_row[2]):
        if name == "exp10_exact": # the second file's result must be the correctly rounded 10^n (Python's literal parser rounds correctly)
            ok, d = b == "%016x" % struct.unpack("<Q", struct.pack("<d", float("1e%s" % a_row[1][0])))[0], 0
        else:
            ka, kb = kind(width, a), kind(width, b)
            if ka != kb: ok, d = False, 0
            elif ka == "nan": ok, d = True, 0
            elif ka != "finite": ok, d = int(a, 16) == int(b, 16), 0
            else:
                d = abs(key(width, a) - key(width, b))
                ok = d <= BOUND.get(name, DEFAULT)
        worst[name] = max(worst.get(name, 0), d)
        if not ok:
            bad += 1
            if bad < 20: print("MISMATCH %s %s: %s vs %s (%d ULP)" % (name, " ".join(a_row[1]), a, b, d))
print("worst ULP per function:", ", ".join("%s %d" % kv for kv in sorted(worst.items())))
sys.exit(1 if bad else 0)
