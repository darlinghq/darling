#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
# Makes a 32-bit PowerPC dylib look as ld -prebind made it: the local relocation of each lazy pointer (in the sections of type
# S_LAZY_SYMBOL_POINTERS) becomes a scattered relocation of type PPC_RELOC_PB_LA_PTR whose value is the pointer's unbound value
# in the file, and the header gets MH_PREBOUND (<mach-o/loader.h>, <mach-o/reloc.h>, <mach-o/ppc/reloc.h>). The current linker
# no longer writes prebound images (it ignores -prebind), so tests/ppc-load/prebound.c gets one this way.
#
#   make_prebound.py <input dylib> <output dylib>
import struct
import sys

MH_MAGIC = 0xFEEDFACE
MH_PREBOUND = 0x10
LC_SEGMENT = 0x1
LC_DYSYMTAB = 0xB
S_LAZY_SYMBOL_POINTERS = 0x7
R_SCATTERED = 0x80000000
PPC_RELOC_VANILLA = 0
PPC_RELOC_PB_LA_PTR = 9

data = bytearray(open(sys.argv[1], "rb").read())
magic, cputype, _, filetype, ncmds, _, flags = struct.unpack_from(">7I", data, 0)
if magic != MH_MAGIC or cputype != 18:
    sys.exit("not a 32-bit PowerPC Mach-O file")

segments, lazy, locrel = [], [], None
at = 28
for _ in range(ncmds):
    cmd, size = struct.unpack_from(">2I", data, at)
    if cmd == LC_SEGMENT:
        vmaddr, = struct.unpack_from(">I", data, at + 24)
        nsects, = struct.unpack_from(">I", data, at + 48)
        segments.append(vmaddr)
        for i in range(nsects):
            s = at + 56 + 68 * i
            addr, ssize, offset = struct.unpack_from(">3I", data, s + 32)
            sflags, = struct.unpack_from(">I", data, s + 56)
            if sflags & 0xFF == S_LAZY_SYMBOL_POINTERS:
                lazy.append((addr, ssize, offset))
    elif cmd == LC_DYSYMTAB:
        locrel = struct.unpack_from(">2I", data, at + 72)
    at += size
if not segments or not lazy or locrel is None:
    sys.exit("no segment, no lazy pointer section or no dynamic symbol table")

base = segments[0]
changed = 0
for i in range(locrel[1]):
    r = locrel[0] + 8 * i
    address, info = struct.unpack_from(">2I", data, r)
    if address & R_SCATTERED:
        continue
    length, rtype = (info >> 5) & 3, info & 0xF
    if length != 2 or rtype != PPC_RELOC_VANILLA:
        continue
    vm = base + address
    for addr, ssize, offset in lazy:
        if addr <= vm < addr + ssize:
            value, = struct.unpack_from(">I", data, offset + vm - addr)
            struct.pack_into(">2I", data, r, R_SCATTERED | (2 << 28) | (PPC_RELOC_PB_LA_PTR << 24) | (address & 0xFFFFFF), value)
            changed += 1
if changed == 0:
    sys.exit("no lazy pointer has a local relocation")
struct.pack_into(">I", data, 24, flags | MH_PREBOUND)
open(sys.argv[2], "wb").write(data)
