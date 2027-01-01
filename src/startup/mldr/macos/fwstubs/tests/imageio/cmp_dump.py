#!/usr/bin/python3 -I
# cmp_dump.py MAC.txt GUEST.txt MACDIR GUESTDIR: compares the lines and the RGBA dumps of img_dump on the Mac and in the guest. Rule: both were drawn into an 8-bit
# premultiplied-last DeviceRGB context of the image's size, so premultiplication and colour space are applied by the respective ImageIO; a pixel "equal" has all four bytes equal,
# "within one step" differs by at most 1 in every byte (rounding of the premultiply or of the colour conversion), "different" otherwise.
import sys, os
def load(p):
    d = {}
    for l in open(p):
        w = l.split()
        if len(w) >= 8: d[(w[0], w[1])] = w[2:]
    return d
m, g = load(sys.argv[1]), load(sys.argv[2]); md, gd = sys.argv[3], sys.argv[4]
res = {"equal": [], "within1": [], "different": [], "status": [], "size": [], "dpi": []}
for k in sorted(set(m) | set(g)):
    a, b = m.get(k), g.get(k)
    if a is None or b is None or a[0] != b[0]:
        res["status"].append((k, a and a[0], b and b[0])); continue
    if a[0] != "ok": res["equal"].append(k); continue
    if a[1:3] != b[1:3] or a[3] != b[3]: res["size"].append((k, a[1:4], b[1:4])); continue
    da = open("%s/%s.%s.rgba" % (md, *k), "rb").read(); db = open("%s/%s.%s.rgba" % (gd, *k), "rb").read()
    mx = max((abs(x - y) for x, y in zip(da, db)), default=0) if len(da) == len(db) else 999
    bad = sum(1 for x, y in zip(da, db) if abs(x - y) > 1) if mx > 1 else 0
    (res["equal"] if mx == 0 else res["within1"] if mx == 1 else res["different"]).append(k if mx <= 1 else (k, mx, bad))
    if a[4:6] != b[4:6]: res["dpi"].append((k, a[4:6], b[4:6]))  # DPIWidth, DPIHeight (a: status w h count dpiW dpiH ...)
for key, v in res.items(): print(key, len(v))
for key in ("status", "size", "different", "dpi"):
    for x in res[key][:60]: print(" ", key, x)
