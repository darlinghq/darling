#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes the data fork of the PowerPC low-memory fixture: a PEF application whose main routine, hand-assembled here so that no
PowerPC toolchain is needed, stores to addresses of the low memory and returns 0, or the number of the address that failed. Sources:
Mac OS Runtime Architectures, chapter 8 (the container, section and loader headers and the relocation instructions) and chapter 2
(transition vectors); the instruction encodings of the PowerPC Microprocessor Family programming environments manual.

usage: gen_pef.py OUTFILE
"""
import struct
import sys

CODE = [
    0x38600001,  # li 3, 1
    0x3CA01234,  # lis 5, 4660
    0x60A55678,  # ori 5, 5, 22136
    0x3C800001,  # lis 4, 1
    0x80C40000,  # lwz 6, 0(4)
    0x2C060000,  # cmpwi 6, 0
    0x4C820020,  # bnelr
    0x90A40000,  # stw 5, 0(4)
    0x80C40000,  # lwz 6, 0(4)
    0x7C062800,  # cmpw 6, 5
    0x4C820020,  # bnelr
    0x38600002,  # li 3, 2
    0x3C800026,  # lis 4, 38
    0x6084000A,  # ori 4, 4, 10
    0x80C40000,  # lwz 6, 0(4)
    0x2C060000,  # cmpwi 6, 0
    0x4C820020,  # bnelr
    0x90A40000,  # stw 5, 0(4)
    0x80C40000,  # lwz 6, 0(4)
    0x7C062800,  # cmpw 6, 5
    0x4C820020,  # bnelr
    0x38600003,  # li 3, 3
    0x3C8000EF,  # lis 4, 239
    0x6084FFFC,  # ori 4, 4, 65532
    0x80C40000,  # lwz 6, 0(4)
    0x2C060000,  # cmpwi 6, 0
    0x4C820020,  # bnelr
    0x90A40000,  # stw 5, 0(4)
    0x80C40000,  # lwz 6, 0(4)
    0x7C062800,  # cmpw 6, 5
    0x4C820020,  # bnelr
    0x38600000,  # li 3, 0
    0x4E800020,  # blr
]
PEF_CODE, PEF_UNPACKED_DATA, PEF_LOADER = 0, 1, 4
SHARE_PROCESS, SHARE_GLOBAL = 1, 4
RELOC_TVECTOR8 = 0x23 << 9


def container():
    code = b"".join(struct.pack(">I", w) for w in CODE)
    data = struct.pack(">II", 0, 0)  # the transition vector of main: code offset 0, data offset 0
    relocs = struct.pack(">H", RELOC_TVECTOR8)
    reloc_at = 56 + 12
    hash_at = reloc_at + len(relocs) + 2
    hdr = struct.pack(">iIiIiIIIIIIIII",
                      1, 0, -1, 0, -1, 0,       # main is at the start of section 1; no init or term
                      0, 0,                     # no imported libraries or symbols
                      1, reloc_at,              # one relocation header
                      hash_at, hash_at,         # no strings
                      0, 0)                     # one hash slot, no exports
    rh = struct.pack(">HHII", 1, 0, len(relocs) // 2, 0)
    loader = hdr + rh + relocs + bytes(2) + bytes(4)

    code_at = 40 + 3 * 28
    code_at += (-code_at) % 16
    data_at = code_at + len(code)
    loader_at = data_at + len(data)

    def section(kind, share, total, unpacked, packed, at):
        return struct.pack(">iIIIIIBBBB", -1, 0, total, unpacked, packed, at, kind, share, 2, 0)

    blob = b"Joy!peffpwpc" + struct.pack(">IIIIIHHI", 1, 0, 0, 0, 0, 3, 2, 0)
    blob += section(PEF_CODE, SHARE_GLOBAL, len(code), len(code), len(code), code_at)
    blob += section(PEF_UNPACKED_DATA, SHARE_PROCESS, len(data), len(data), len(data), data_at)
    blob += section(PEF_LOADER, SHARE_GLOBAL, 0, 0, len(loader), loader_at)
    blob += bytes(code_at - len(blob)) + code + data + loader
    return blob


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as f:
        f.write(container())
