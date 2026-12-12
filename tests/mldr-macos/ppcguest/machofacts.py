#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# machofacts.py FILE: facts of a thin 32-bit big-endian Mach-O (Apple otool misreads ppc dylibs), one key=value per line.
import struct, sys
d = open(sys.argv[1], 'rb').read()
magic, cpu, _, ftype, ncmds, size, _ = struct.unpack_from('>7I', d, 0)
assert magic == 0xfeedface, 'not a thin big-endian 32-bit Mach-O'
deps, ident, kinds, off = [], '', [], 28
for _ in range(ncmds):
    cmd, csz = struct.unpack_from('>2I', d, off)
    kinds.append(cmd)
    if cmd in (0xc, 0x80000018, 0x8000001f, 0xd):
        nm = d[off + struct.unpack_from('>I', d, off + 8)[0]:off + csz].split(b'\0')[0].decode()
        if cmd == 0xd: ident = nm
        else: deps.append(nm)
    off += csz
print('cputype=%d' % cpu); print('filetype=%d' % ftype); print('id=%s' % ident); print('deps=%s' % ','.join(deps))
print('dyld_info_only=%d' % (0x80000022 in kinds)); print('classic_dyld_info=%d' % (0x22 in kinds)); print('unixthread=%d' % (5 in kinds))
