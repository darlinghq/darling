#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""add_relocations.py <object> <library>: gives a ppc library the local relocations of its instructions.

The linker writes a library with addresses in its code, but leaves out the relocations that dyld needs to move it. They
are made here from those of the object file, whose __text is the first one in the library."""
import struct
import sys

LC_SEGMENT, LC_DYSYMTAB = 0x1, 0xb
S_ATTR_LOC_RELOC = 0x100
R_SCATTERED = 0x80000000
PAIR, HI16, LO16, HA16, LO14 = 1, 4, 5, 6, 7


class Image:
    def __init__(self, name):
        with open(name, "rb") as f:
            self.data = bytearray(f.read())
        self.sections, self.segments, self.dysymtab = [], {}, None
        offset = 28
        for _ in range(self.word(16)):
            command, size = self.word(offset), self.word(offset + 4)
            if command == LC_SEGMENT:
                self.segments[bytes(self.data[offset + 8:offset + 24]).rstrip(b"\0")] = offset
                for i in range(self.word(offset + 48)):
                    section = offset + 56 + 68 * i
                    name = bytes(self.data[section:section + 16]).rstrip(b"\0")
                    self.sections.append((name, section, *(self.word(section + 32 + 4 * k) for k in range(3))))
            elif command == LC_DYSYMTAB:
                self.dysymtab = offset
            offset += size

    def word(self, offset):
        return struct.unpack_from(">I", self.data, offset)[0]

    def put(self, offset, value):
        struct.pack_into(">I", self.data, offset, value)

    def section(self, name):
        return next(s for s in self.sections if s[0] == name)


def main():
    obj, lib = Image(sys.argv[1]), Image(sys.argv[2])
    _, header, _, _, fileoff = obj.section(b"__text")
    _, lib_header, lib_text, _, lib_fileoff = lib.section(b"__text")
    first, count = obj.word(header + 48), obj.word(header + 52)
    entries = [(obj.word(first + 8 * i), obj.word(first + 8 * i + 4)) for i in range(count)]
    result = []
    for (address, info), (pair, pair_info) in zip(entries, entries[1:]):
        scattered = address & R_SCATTERED
        kind = (address >> 24) & 15 if scattered else info & 15
        if kind not in (HI16, LO16, HA16, LO14):
            continue
        where = address & 0xffffff if scattered else address
        half = obj.word(fileoff + where) & 0xffff
        other = pair & 0xffff
        if kind == HI16:
            target = half << 16 | other
        elif kind == HA16:
            target = ((half << 16) + (other ^ 0x8000) - 0x8000) & 0xffffffff
        else:
            low = half & 0xfffc if kind == LO14 else half
            target = other << 16 | low
            if not pair & R_SCATTERED and low & 0x8000 and uses_adjusted(entries):
                target = (target - 0x10000) & 0xffffffff
        inside = info if scattered else target
        ordinal, (name, _, start, _, _) = next((n, s) for n, s in enumerate(obj.sections, 1) if s[2] <= inside < s[2] + s[3])
        lib_ordinal = next(n for n, s in enumerate(lib.sections, 1) if s[0] == name)
        final = target - start + lib.sections[lib_ordinal - 1][2]
        high = (final + 0x8000 if kind == HA16 or uses_adjusted(entries) else final) >> 16 & 0xffff
        low = final & 0xffff
        written = lib.word(lib_fileoff + where) & 0xffff
        wanted = high if kind in (HI16, HA16) else low
        if (written & 0xfffc if kind == LO14 else written) != wanted:
            sys.exit("the instruction at %#x has %#x, not %#x" % (where, written, wanted))
        result.append(struct.pack(">II", lib_text + where, lib_ordinal << 8 | 2 << 5 | kind))
        result.append(struct.pack(">II", low if kind in (HI16, HA16) else high, 0xffffff << 8 | 2 << 5 | PAIR))
    if not result:
        sys.exit("no relocated instructions in " + sys.argv[1])

    lib.data += bytes(-len(lib.data) % 8)
    lib.put(lib.dysymtab + 72, len(lib.data))
    lib.put(lib.dysymtab + 76, len(result))
    lib.data += b"".join(result)
    linkedit = lib.segments[b"__LINKEDIT"]
    size = len(lib.data) - lib.word(linkedit + 32)
    lib.put(linkedit + 36, size)
    lib.put(linkedit + 28, (size + 0xfff) & ~0xfff)
    lib.put(lib_header + 56, lib.word(lib_header + 56) | S_ATTR_LOC_RELOC)
    with open(sys.argv[2], "wb") as f:
        f.write(lib.data)


def uses_adjusted(entries):
    return any(((a >> 24) & 15 if a & R_SCATTERED else i & 15) == HA16 for a, i in entries)


if __name__ == "__main__":
    main()
