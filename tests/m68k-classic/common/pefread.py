# SPDX-License-Identifier: GPL-3.0-only
"""Readers for PEF containers (RT chapter 8), independent of libpef: the big-endian field reader, the pattern-initialization
expander (RT 8-10 to 8-13) and the relocation interpreter (Listing 8-6, Table 8-5), for the opcodes the fixtures use.
A fixture's checker puts them to work on its own container; anything else fails loudly."""
import struct

from rsrcfile import Fail, need


def be(fmt, blob, at):
    return struct.unpack_from(">" + fmt, blob, at)


def parse_pidata(src, total):
    """RT 8-10 to 8-13: zero (000), blockCopy (001), repeatedBlock (010); the other opcodes are not used here."""
    out = bytearray()
    i = 0

    def arg(i):
        v = 0
        while True:
            need(i < len(src), "pattern data argument runs off the section")
            b = src[i]
            i += 1
            v = (v << 7) | (b & 0x7F)
            if not b & 0x80:
                return v, i

    while i < len(src):
        op, count = src[i] >> 5, src[i] & 0x1F
        i += 1
        if count == 0:
            count, i = arg(i)
        if op == 0:
            out += bytes(count)
        elif op == 1:
            need(i + count <= len(src), "blockCopy runs off the section")
            out += src[i:i + count]
            i += count
        elif op == 2:
            rep, i = arg(i)
            need(i + count <= len(src), "repeatedBlock runs off the section")
            out += src[i:i + count] * (rep + 1)
            i += count
        else:
            raise Fail("pattern data opcode %d is not used by this fixture" % op)
    need(len(out) == total, "pattern data expands to %d bytes, the section says %d" % (len(out), total))
    return bytes(out)


def cstr(blob, at):
    end = blob.index(b"\0", at)
    return blob[at:end]


def run_relocs(relocs, size):
    """RT Listing 8-6 and Table 8-5: the opcodes of this fixture. Returns [(offset, kind)] for each 4-byte word it touches,
    kind one of 'C' (+code base), 'D' (+data base), 'import N'."""
    touched = []
    pos = 0
    i = 0
    while i < len(relocs):
        b = relocs[i]
        i += 1
        if b >> 12 == 0x8:  # RelocIncrPosition
            pos += (b & 0xFFF) + 1
        elif b >> 9 == 0x20:  # RelocBySectC
            for _ in range((b & 0x1FF) + 1):
                touched.append((pos, "C"))
                pos += 4
        elif b >> 9 == 0x21:  # RelocBySectD
            for _ in range((b & 0x1FF) + 1):
                touched.append((pos, "D"))
                pos += 4
        elif b >> 9 == 0x22:  # RelocTVector12
            for _ in range((b & 0x1FF) + 1):
                touched += [(pos, "C"), (pos + 4, "D")]
                pos += 12
        elif b >> 9 == 0x23:  # RelocTVector8
            for _ in range((b & 0x1FF) + 1):
                touched += [(pos, "C"), (pos + 4, "D")]
                pos += 8
        elif b >> 9 == 0x30:  # RelocSmByImport
            touched.append((pos, "import %d" % (b & 0x1FF)))
            pos += 4
        else:
            raise Fail("relocation block 0x%04X is not used by this fixture" % b)
        need(pos <= size, "relocations run past the data section")
    return touched
