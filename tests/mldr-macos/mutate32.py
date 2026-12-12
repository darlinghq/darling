#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Craft malformed 32-bit (i386) Mach-O test inputs from a valid thin image made by src/startup/mldr-macos/emu/fex/mkguest.py.
Usage: mutate32.py KIND SRC DST (run with python3 -I). Kind fat4k also needs SRC to be the i386 image."""
import struct
import sys

LC_SEGMENT, LC_UNIXTHREAD = 1, 5
HDR = 28


def commands(d):
    ncmds = struct.unpack_from("<I", d, 16)[0]
    off = HDR
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<II", d, off)
        yield cmd, off, size
        off += size


def seg(d, name):
    for cmd, off, _ in commands(d):
        if cmd == LC_SEGMENT and d[off + 8:off + 24].rstrip(b"\0") == name:
            return off
    raise SystemExit("segment not found")


def thread(d):
    for cmd, off, _ in commands(d):
        if cmd == LC_UNIXTHREAD:
            return off
    raise SystemExit("no LC_UNIXTHREAD")


# 32-bit segment command: vmaddr +24, vmsize +28, fileoff +32, filesize +36, maxprot +40, initprot +44
def put(d, off, v): struct.pack_into("<I", d, off, v)


def fat(thin, offset, size, cputype=7):
    hdr = struct.pack(">IIIIIII", 0xCAFEBABE, 1, cputype, 3, offset, size, 12)
    return hdr + b"\0" * (offset - len(hdr)) + thin


def main():
    kind, src, dst = sys.argv[1:4]
    d = bytearray(open(src, "rb").read())
    out = d
    text, data, th = seg(d, b"__TEXT"), seg(d, b"__DATA"), thread(d)
    if kind == "tail":  # junk after the 0x100 data file bytes up to the end of the data page
        out = d + b"\xaa" * (0x2000 - len(d))
    elif kind == "tail_eq":  # vmsize == filesize == 0x100: the rest of the file page is not bss but must still read as zero
        put(d, data + 28, 0x100)
        out = d + b"\xaa" * (0x2000 - len(d))
    elif kind == "top":  # __DATA as the last page of the window (anonymous), ends exactly at 4 GiB
        put(d, data + 24, 0xFFFFF000); put(d, data + 32, 0); put(d, data + 36, 0)
    elif kind == "short_thread": put(d, th + 4, 72)  # cmdsize below 16 + 4 * 16
    elif kind == "xonly": put(d, text + 44, 4)  # execute-only __TEXT
    elif kind == "tail_ro":  # the same, but __DATA is read-only
        put(d, data + 44, 1)
        out = d + b"\xaa" * (0x2000 - len(d))
    elif kind == "pie": put(d, 24, struct.unpack_from("<I", d, 24)[0] | 0x200000)  # MH_PIE: slid into the upper half
    elif kind == "bss": put(d, data + 28, 0x3000)  # 2 more bss pages after the file-backed one
    elif kind == "wx": put(d, text + 44, 7)
    elif kind == "unaligned": put(d, text + 24, 0x1800)
    elif kind == "beyond_eof": put(d, data + 32, 0x100000)
    elif kind == "bad_thread": put(d, th + 8, 99)
    elif kind == "bad_count": put(d, th + 12, 17)
    elif kind == "entry_nonexec": put(d, th + 16 + 4 * 10, 0x2000)
    elif kind == "outside_hi": put(d, data + 24, 0xFFFFF000); put(d, data + 28, 0x2000)
    elif kind == "outside_lo": put(d, text + 24, 0)
    elif kind == "wide_magic": put(d, 0, 0xFEEDFACF)
    elif kind == "short_seg": put(d, text + 4, 40)
    elif kind == "overlap_seg": put(d, data + 24, 0x1000)
    elif kind == "fat4k": out = fat(bytes(d), 0x1000, len(d))  # slice on a 4 KiB boundary, not 16 KiB
    elif kind == "fat_unaligned": out = fat(bytes(d), 0x1800, len(d))
    elif kind == "fat_x64_only": out = fat(bytes(d), 0x4000, len(d), 0x01000007)
    else: raise SystemExit("unknown kind " + kind)
    open(dst, "wb").write(out)


main()
