#!/usr/bin/python3 -I
# phys_variants.py IN.png OUTDIR: writes copies of one png (a picture of your own, none is committed) with other pHYs chunks, named pHYs-<case>.png:
# 96, 300, 25, 1000 dpi, 72x144 dpi, unit 0 (aspect only), 2.54 dpi. Dump them on the Mac and in a guest (cmp_fixed.py) and compare the DPIWidth/DPIHeight.
# Measured on the Mac: unit 1 gives px/m * 0.0254, unit 0 and 2.54 dpi give no key, and a png without pHYs gives no key (no default of 72).
import os, struct, sys, zlib
d = open(sys.argv[1], "rb").read(); out = sys.argv[2]; os.makedirs(out, exist_ok=True)
for px, py, u, name in ((3780, 3780, 1, "96"), (11811, 11811, 1, "300"), (1000, 1000, 1, "25"), (39370, 39370, 1, "1000"), (2835, 5670, 1, "72x144"), (2835, 2835, 0, "unit0"), (100, 100, 1, "2.54")):
    o = d[:8]; i = 8
    while i + 8 <= len(d):
        n, t = struct.unpack(">I4s", d[i:i + 8]); ch = d[i:i + 12 + n]
        if t == b"pHYs":
            b = struct.pack(">IIB", px, py, u); ch = struct.pack(">I", 9) + b"pHYs" + b + struct.pack(">I", zlib.crc32(b"pHYs" + b))
        o += ch; i += 12 + n
        if t == b"IEND": break
    open("%s/pHYs-%s.png" % (out, name), "wb").write(o)
