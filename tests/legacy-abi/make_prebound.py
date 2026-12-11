#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# make_prebound.py <thin ppc executable> <output>
#
# Turns a ppc executable into one that is prebound the way a program of Mac OS X 10.2 to 10.4 is. The executable gets
# MH_PREBOUND, every lazy symbol pointer of it holds an address the libraries had when it was prebound (here a value
# that no mapped page contains), and a scattered relocation entry of type PPC_RELOC_PB_LA_PTR for each pointer holds
# the value the pointer has when it is not bound (what dyld puts back when the prebinding is not usable, which is
# always the case when a library is not where it was). The entries go to a new copy of the local relocations at the end
# of __LINKEDIT.
import struct
import sys

MH_PREBOUND = 0x10
S_LAZY_SYMBOL_POINTERS = 7
PPC_RELOC_PB_LA_PTR = 9
PREBOUND_VALUE = 0x90001234
PAGE = 0x1000


def main(src, dst):
    data = bytearray(open(src, "rb").read())
    magic, cpu, sub, ftype, ncmds, sizeofcmds, flags = struct.unpack(">7I", data[:28])
    if magic != 0xFEEDFACE or cpu != 18 or ftype != 2:
        sys.exit("not a thin ppc executable")
    struct.pack_into(">I", data, 24, flags | MH_PREBOUND)

    off = 28
    segments = []
    dysymtab = None
    linkedit = None
    for _ in range(ncmds):
        cmd, size = struct.unpack(">II", data[off:off + 8])
        if cmd == 1:
            name = bytes(data[off + 8:off + 24]).split(b"\0")[0]
            vmaddr, vmsize, fileoff, filesize, _, _, nsects, _ = struct.unpack(">8I", data[off + 24:off + 56])
            segments.append((off, name, vmaddr, fileoff, nsects))
            if name == b"__LINKEDIT":
                linkedit = off
        elif cmd == 0xB:
            dysymtab = off
        off += size
    if dysymtab is None or linkedit is None:
        sys.exit("no dynamic symbol table or __LINKEDIT")

    new = []
    for seg_off, name, vmaddr, fileoff, nsects in segments:
        for i in range(nsects):
            sect = seg_off + 56 + i * 68
            addr, size = struct.unpack(">2I", data[sect + 32:sect + 40])
            sect_flags = struct.unpack(">I", data[sect + 56:sect + 60])[0]
            if sect_flags & 0xFF != S_LAZY_SYMBOL_POINTERS:
                continue
            for pointer in range(addr, addr + size, 4):
                file_pos = fileoff + (pointer - vmaddr)
                original = struct.unpack(">I", data[file_pos:file_pos + 4])[0]
                struct.pack_into(">I", data, file_pos, PREBOUND_VALUE)
                # r_scattered, r_pcrel 0, r_length 2 (four bytes), r_type, r_address
                word = (1 << 31) | (2 << 28) | (PPC_RELOC_PB_LA_PTR << 24) | pointer
                new.append(struct.pack(">II", word, original))
    if not new:
        sys.exit("no lazy symbol pointers")

    locreloff, nlocrel = struct.unpack(">2I", data[dysymtab + 8 + 16 * 4:dysymtab + 8 + 18 * 4])
    old = bytes(data[locreloff:locreloff + nlocrel * 8])
    while len(data) % 4:
        data.append(0)
    new_off = len(data)
    data += old + b"".join(new)
    struct.pack_into(">2I", data, dysymtab + 8 + 16 * 4, new_off, nlocrel + len(new))

    vmaddr, vmsize, fileoff, filesize = struct.unpack(">4I", data[linkedit + 24:linkedit + 40])
    filesize = len(data) - fileoff
    vmsize = (filesize + PAGE - 1) // PAGE * PAGE
    struct.pack_into(">4I", data, linkedit + 24, vmaddr, vmsize, fileoff, filesize)
    open(dst, "wb").write(data)
    print("%d lazy pointers made prebound" % len(new))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
