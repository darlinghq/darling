#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Craft malformed arm64 Mach-O test inputs from a valid image. Usage: mutate.py KIND SRC DST (run with python3 -I)."""
import struct
import sys

LC_SEGMENT_64, LC_UNIXTHREAD = 0x19, 0x5


def commands(data):
    ncmds = struct.unpack_from("<I", data, 16)[0]
    off = 32
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<II", data, off)
        yield cmd, off
        off += size


def find_seg(data, name):
    for cmd, off in commands(data):
        if cmd == LC_SEGMENT_64 and data[off + 8:off + 24].rstrip(b"\0") == name:
            return off
    raise SystemExit("segment %r not found" % name)


def find_thread(data):
    for cmd, off in commands(data):
        if cmd == LC_UNIXTHREAD:
            return off
    raise SystemExit("no LC_UNIXTHREAD")


def main():
    kind, src, dst = sys.argv[1:4]
    d = bytearray(open(src, "rb").read())
    text, data = find_seg(d, b"__TEXT"), find_seg(d, b"__DATA")
    if kind == "wx":  # __TEXT initprot = rwx
        struct.pack_into("<I", d, text + 60, 7)
    elif kind == "unaligned":  # __TEXT vmaddr off the 16K grid
        vmaddr = struct.unpack_from("<Q", d, text + 24)[0]
        struct.pack_into("<Q", d, text + 24, vmaddr + 0x1000)
    elif kind == "beyond_eof":  # __DATA file offset past the end of the file
        struct.pack_into("<Q", d, data + 40, len(d) + 0x100000 & ~0x3FFF)
    elif kind == "bad_thread":  # unknown thread-state flavor
        struct.pack_into("<I", d, find_thread(d) + 8, 99)
    elif kind == "entry_nonexec":  # pc points into __DATA
        t = find_thread(d)
        struct.pack_into("<Q", d, t + 16 + 32 * 8, struct.unpack_from("<Q", d, data + 24)[0])
    else:
        raise SystemExit("unknown kind " + kind)
    open(dst, "wb").write(d)


main()
