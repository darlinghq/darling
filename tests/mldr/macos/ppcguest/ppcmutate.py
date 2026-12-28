#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# ppcmutate.py KIND IN OUT: a crafted copy of a thin ppc Mach-O (all fields big-endian).
import struct, sys
kind, src, dst = sys.argv[1:4]
d = bytearray(open(src, 'rb').read())
ncmds = struct.unpack_from('>I', d, 16)[0]

def cmd(code):
    off = 28
    for _ in range(ncmds):
        c, sz = struct.unpack_from('>2I', d, off)
        if c == code: return off, sz
        off += sz
    sys.exit('no load command %#x' % code)

info = cmd(0x80000022)[0]                 # dyld info: rebase off/size at +8/+12, bind off/size at +16/+20
if kind.startswith('bind_size_'):       # a bind stream cut after N bytes
    struct.pack_into('>I', d, info + 20, int(kind[10:]))
elif kind.startswith('rebase_size_'):
    struct.pack_into('>I', d, info + 12, int(kind[12:]))
elif kind == 'rebase_midstate':          # 4 bytes (a multiple of 4) that end after a non-action opcode
    o = struct.unpack_from('>I', d, info + 8)[0]
    d[o:o + 4] = bytes([0x11, 0x21, 0x04, 0x40])
    struct.pack_into('>I', d, info + 12, 4)
elif kind == 'rebase_type':              # SET_TYPE_IMM(1) becomes TEXT_ABSOLUTE32
    d[struct.unpack_from('>I', d, info + 8)[0]] = 0x12
elif kind == 'thread_short':             # LC_UNIXTHREAD cmdsize below the 40-word state
    struct.pack_into('>I', d, cmd(5)[0] + 4, 168)
elif kind == 'data_ro':                  # __DATA flagged SG_READ_ONLY: read-only once bound
    off = 28
    for _ in range(ncmds):
        c, sz = struct.unpack_from('>2I', d, off)
        if c == 1 and d[off + 8:off + 14] == b'__DATA': struct.pack_into('>I', d, off + 52, 0x10)
        off += sz
else:
    sys.exit('unknown kind ' + kind)
open(dst, 'wb').write(d)
