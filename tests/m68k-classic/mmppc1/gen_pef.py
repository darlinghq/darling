#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes the data fork of the 68k-to-PowerPC Mixed Mode fixture: DATA_OFFSET bytes that are not a PEF header (so the launcher takes the
file for a classic application, not a PEF one), then a PowerPC PEF container of three exported routines, hand-assembled here so that no
PowerPC toolchain is needed. Sources: Mac OS Runtime Architectures, chapter 8 (the container, section and loader headers, the relocation
instructions, the export hash table and its hash word) and chapter 2 (transition vectors); the PowerPC instruction encodings of the
PowerPC Microprocessor Family programming environments manual.

usage: gen_pef.py OUTFILE [--lead-only | --bare]
  --lead-only  only the DATA_OFFSET bytes, no container (the application of the 24 mode, whose fragment is in another file)
  --bare       only the container, from the first byte (that other file)

  section 0  code:      Combine(a, b) = (a << 4) + b; Bump: (*r2)++; GetCount: return *r2
  section 1  data:      the counter (PPC_COUNT_START), a pad long, the three transition vectors {code offset, 0}
  section 2  loader:    no imports, one relocation run of three RelocTVector8 (+ code base, + data base: r2 is the data section),
                        four exports in one hash slot: MMCombine, MMBump, MMGetCount (transition vectors in section 1) and MMCounter,
                        the counter as a direct data area (TOC) symbol, class 3
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import incparse  # noqa: E402

INC = incparse.load(os.path.join(HERE, "mmppc1.inc"))

BLR = 0x4E800020
CODE = [
    # Combine at 0: rlwinm r3,r3,4,0,27 (slwi r3,r3,4); add r3,r3,r4; blr
    0x54632036, 0x7C632214, BLR,
    # Bump at 12: lwz r11,0(r2); addi r11,r11,1; stw r11,0(r2); blr
    0x81620000, 0x396B0001, 0x91620000, BLR,
    # GetCount at 28: lwz r3,0(r2); blr
    0x80620000, BLR,
]
ROUTINES = ((b"MMCombine", 0), (b"MMBump", 12), (b"MMGetCount", 28))
TV_AT = 8  # the first transition vector in the data section
SYMBOL_CLASS_TVECT, SYMBOL_CLASS_TOC = 2, 3
# the exports: name, class, offset in the data section
EXPORTS = tuple((name, SYMBOL_CLASS_TVECT, TV_AT + 8 * i) for i, (name, _) in enumerate(ROUTINES)) + ((b"MMCounter", SYMBOL_CLASS_TOC, 0),)
PEF_CODE, PEF_UNPACKED_DATA, PEF_LOADER = 0, 1, 4
SHARE_PROCESS, SHARE_GLOBAL = 1, 4
RELOC_INCR_POSITION = 0x8 << 12
RELOC_TVECTOR8 = 0x23 << 9


def hash_word(name):
    """RT chapter 8, the export hash word: a pseudo-rotating accumulator (a signed 32-bit value), the name's length in the upper half."""
    acc = 0
    for c in name:
        high = (acc >> 16) | (0xFFFF0000 if acc & 0x80000000 else 0)
        acc = (((acc << 1) - high) ^ c) & 0xFFFFFFFF
    return (len(name) << 16) | ((acc ^ (acc >> 16)) & 0xFFFF)


def container():
    code = b"".join(struct.pack(">I", w) for w in CODE)
    data = struct.pack(">II", INC["PPC_COUNT_START"], 0) + b"".join(struct.pack(">II", off, 0) for _, off in ROUTINES)
    relocs = struct.pack(">HH", RELOC_INCR_POSITION | (TV_AT - 1), RELOC_TVECTOR8 | (len(ROUTINES) - 1))
    strings = b"".join(name for name, _, _ in EXPORTS)
    name_at, at = [], 0
    for name, _, _ in EXPORTS:
        name_at.append(at)
        at += len(name)
    strings += bytes((-len(strings)) % 4)
    rh_at = 56
    reloc_at = rh_at + 12
    strings_at = reloc_at + len(relocs)
    hash_at = strings_at + len(strings)
    hdr = struct.pack(">iIiIiIIIIIIIII",
                      -1, 0, -1, 0, -1, 0,      # no main, init or term
                      0, 0,                     # no imported libraries or symbols
                      1, reloc_at,              # one relocation header
                      strings_at, hash_at,
                      0,                        # hash table power 0: one slot
                      len(EXPORTS))
    rh = struct.pack(">HHII", 1, 0, len(relocs) // 2, 0)
    hash_table = struct.pack(">I", (len(EXPORTS) << 18) | 0)  # the one slot: every export, from index 0
    keys = b"".join(struct.pack(">I", hash_word(name)) for name, _, _ in EXPORTS)
    exports = b"".join(struct.pack(">IIh", (cls << 24) | name_at[i], value, 1) for i, (_, cls, value) in enumerate(EXPORTS))
    loader = hdr + rh + relocs + strings + hash_table + keys + exports
    assert len(hdr) == 56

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


def main(argv):
    if len(argv) not in (2, 3) or argv[2:] not in ([], ["--lead-only"], ["--bare"]):
        sys.exit(__doc__)
    offset = 0 if argv[2:] == ["--bare"] else INC["DATA_OFFSET"]
    lead = b"mmppc1: a classic application whose data fork holds a PowerPC fragment"
    lead = lead[:offset].ljust(offset, b"\0")
    with open(argv[1], "wb") as f:
        f.write(lead + (b"" if argv[2:] == ["--lead-only"] else container()))


if __name__ == "__main__":
    main(sys.argv)
