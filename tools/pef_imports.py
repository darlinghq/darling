#!/usr/bin/env python3
"""List the libraries and symbols a PEF (classic Mac OS CFM) container imports.

Usage: pef_imports.py FILE [OFFSET]
  OFFSET: byte offset of the PEF container inside FILE (default 0); needed for
          fat binaries or files where the fragment doesn't start the data fork.
Layout per Inside Macintosh: Mac OS Runtime Architectures, ch. 8.
"""
import struct
import sys

CLASSES = {0: "code", 1: "data", 2: "tvector", 3: "toc", 4: "glue"}


def cstr(buf, off):
    end = buf.index(b"\0", off)
    return buf[off:end].decode("mac_roman")


def main():
    path = sys.argv[1]
    base = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0
    data = open(path, "rb").read()[base:]

    tag1, tag2, arch = struct.unpack_from(">4s4s4s", data, 0)
    if (tag1, tag2) != (b"Joy!", b"peff"):
        sys.exit(f"not a PEF container at offset {base:#x}")
    section_count, = struct.unpack_from(">H", data, 32)
    print(f"architecture: {arch.decode()}  sections: {section_count}")

    loader = None
    for i in range(section_count):
        (_name, _addr, _total, _unpacked, length, offset,
         kind) = struct.unpack_from(">iIIIIIB", data, 40 + 28 * i)
        if kind == 4:  # loader section
            loader = data[offset:offset + length]
    if loader is None:
        sys.exit("no loader section")

    (_ms, _mo, _is, _io, _ts, _to, lib_count, sym_count, _rsc, _rio,
     strings_off, _eho, _ehp, export_count) = struct.unpack_from(">14I", loader, 0)

    lib_table = 56
    sym_table = lib_table + 24 * lib_count
    for i in range(lib_count):
        (name_off, _old, _cur, count, first,
         options) = struct.unpack_from(">5IB", loader, lib_table + 24 * i)
        flags = []
        if options & 0x40:
            flags.append("weak")
        if options & 0x80:
            flags.append("init-before")
        lib = cstr(loader, strings_off + name_off)
        print(f"\n{lib}  ({count} symbols{', ' + ', '.join(flags) if flags else ''})")
        for j in range(first, first + count):
            word, = struct.unpack_from(">I", loader, sym_table + 4 * j)
            cls = (word >> 24) & 0x0F
            weak = " [weak]" if word & 0x80000000 else ""
            name = cstr(loader, strings_off + (word & 0xFFFFFF))
            print(f"  {CLASSES.get(cls, cls):8} {name}{weak}")

    print(f"\ntotal imported symbols: {sym_count}   exported symbols: {export_count}")


if __name__ == "__main__":
    main()
