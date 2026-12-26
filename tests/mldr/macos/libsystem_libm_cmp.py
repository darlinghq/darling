# SPDX-License-Identifier: GPL-3.0-only
# libsystem_libm_cmp.py HOST GUEST: compares two output files of libsystem_libm.c line by line. Exact (bit-identical) for fmod and modf,
# at most 2 ULP for every other function (musl and Apple's libm each stay under 1 ULP of the true value), and for any function a NaN
# on one side is a NaN on the other. Prints the worst ULP per function; exit 1 on a mismatch.
import sys

BOUND = {"fmod": 0, "modf": 0}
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

def is_nan(width, h):
    v = int(h, 16)
    if width == 64: return (v >> 52) & 0x7ff == 0x7ff and v & ((1 << 52) - 1)
    return (v >> 23) & 0xff == 0xff and v & ((1 << 23) - 1)

host, guest = parse(sys.argv[1]), parse(sys.argv[2])
if len(host) != len(guest) or len(host) < 300:
    print("FAIL: %d host rows, %d guest rows" % (len(host), len(guest))); sys.exit(1)
worst, bad = {}, 0
for h, g in zip(host, guest):
    if h[0] != g[0] or h[1] != g[1]:
        print("FAIL: row mismatch", h, g); sys.exit(1)
    width = 32 if h[0] in ("expf", "tanhf") else 64
    for a, b in zip(h[2], g[2]):
        if is_nan(width, a) or is_nan(width, b):
            ok, d = bool(is_nan(width, a)) == bool(is_nan(width, b)), 0
        else:
            d = abs(key(width, a) - key(width, b))
            ok = d <= BOUND.get(h[0], DEFAULT)
            if int(a, 16) & ~(1 << (width - 1)) == 0 or int(b, 16) & ~(1 << (width - 1)) == 0: ok = a == b # a zero keeps its sign
        worst[h[0]] = max(worst.get(h[0], 0), d)
        if not ok:
            bad += 1
            print("MISMATCH %s %s: host %s guest %s (%d ULP)" % (h[0], " ".join(h[1]), a, b, d))
print("worst ULP per function:", ", ".join("%s %d" % kv for kv in sorted(worst.items())))
sys.exit(1 if bad else 0)
