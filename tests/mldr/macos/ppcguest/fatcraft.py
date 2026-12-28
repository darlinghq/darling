#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# fatcraft.py IN OUT KIND: wrap a thin ppc Mach-O: "ppc" = one ppc row, "other" = one row of another cputype (no ppc slice).
import struct, sys
d = open(sys.argv[1], 'rb').read()
cpu = {'ppc': 18, 'other': 7}[sys.argv[3]]
open(sys.argv[2], 'wb').write(struct.pack('>7I', 0xcafebabe, 1, cpu, 0, 0x1000, len(d), 12) + b'\0' * (0x1000 - 28) + d)
