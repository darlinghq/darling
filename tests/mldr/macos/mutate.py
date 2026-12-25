#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Craft malformed Mach-O test inputs from a valid thin image.
Usage: mutate.py KIND ARCH SRC DST   (ARCH is arm64 or x86_64; run with python3 -I).
KIND tail and tail_ro print "ADDR LEN" (the bytes the guest must see as zero)."""
import struct
import sys

LC_SEGMENT_64, LC_UNIXTHREAD = 0x19, 0x5
PC_INDEX = {"arm64": 32, "x86_64": 16}  # uint64 index of pc/rip after the 16-byte command header
FAT_OFF = 0x4000  # a multiple of every host page size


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


def seg(d, off):  # vmaddr, vmsize, fileoff, filesize
    return struct.unpack_from("<QQQQ", d, off + 24)


def fat(thin, magic, cputype, offset, size, count=1, wide=False, e=">"):
    """A fat file: header, one table row, slice at FAT_OFF. offset/size override the real values."""
    sub = struct.unpack_from("<I", thin, 8)[0]
    hdr = struct.pack(e + "II", magic, count)
    if wide:
        hdr += struct.pack(e + "IIQQII", cputype, sub, offset, size, 14, 0)
    else:
        hdr += struct.pack(e + "IIIII", cputype, sub, offset, size, 14)
    return hdr + b"\0" * (FAT_OFF - len(hdr)) + thin


def main():
    kind, arch, src, dst = sys.argv[1:5]
    d = bytearray(open(src, "rb").read())
    out = d
    cputype = struct.unpack_from("<I", d, 4)[0]
    text, data = find_seg(d, b"__TEXT"), find_seg(d, b"__DATA")
    if kind == "wx":  # __TEXT initprot = rwx
        struct.pack_into("<I", d, text + 60, 7)
    elif kind == "unaligned":  # __TEXT vmaddr off the page grid
        struct.pack_into("<Q", d, text + 24, seg(d, text)[0] + 0x1000 // 2)
    elif kind == "beyond_eof":  # __DATA file offset past the end of the file
        struct.pack_into("<Q", d, data + 40, (len(d) + 0x100000) & ~0x3FFF)
    elif kind == "bad_thread":  # unknown thread-state flavor
        struct.pack_into("<I", d, find_thread(d) + 8, 99)
    elif kind == "entry_nonexec":  # pc points into __DATA
        struct.pack_into("<Q", d, find_thread(d) + 16 + PC_INDEX[arch] * 8, seg(d, data)[0])
    elif kind == "truncated_lc":  # header promises one more load command than the buffer holds
        struct.pack_into("<I", d, 16, struct.unpack_from("<I", d, 16)[0] + 1)
    elif kind == "overlap_seg":  # __DATA on top of __TEXT
        struct.pack_into("<Q", d, data + 24, seg(d, text)[0])
    elif kind == "outside_hi":  # __DATA runs far past the top of the guest window
        struct.pack_into("<Q", d, data + 32, 1 << 48)
    elif kind == "outside_lo":  # __TEXT below the guest window
        struct.pack_into("<Q", d, text + 24, 0x8000)
    elif kind in ("tail", "tail_ro"):
        # shrink __DATA filesize by 0x100 and make the file bytes there 0xAA: a loader that does not
        # zero the rest of the last file page leaves the guest seeing 0xAA
        _, vmsize, fileoff, filesize = seg(d, data)
        new, n = filesize - 0x100, 0x100
        assert new > 0 and vmsize >= filesize and new & 0xFFF, "unexpected __DATA layout"
        assert not any(d[fileoff + new:fileoff + filesize]), "__DATA tail is not padding"
        struct.pack_into("<Q", d, data + 48, new)
        d[fileoff + new:fileoff + filesize] = b"\xaa" * n
        if kind == "tail_ro":
            struct.pack_into("<I", d, data + 60, 1)
        print("0x%x 0x%x" % (seg(d, data)[0] + new, n))
    elif kind == "fat_ok64":
        out = fat(bytes(d), 0xCAFEBABF, cputype, FAT_OFF, len(d), wide=True)
    elif kind == "fat_le32":  # byte-swapped table, magic bytes be ba fe ca
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF, len(d), e="<")
    elif kind == "fat_le64":
        out = fat(bytes(d), 0xCAFEBABF, cputype, FAT_OFF, len(d), wide=True, e="<")
    elif kind == "fat_empty":
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF, 0)
    elif kind == "fat_wrong_arch":
        out = fat(bytes(d), 0xCAFEBABE, 7, FAT_OFF, len(d))  # i386 only
    elif kind == "fat_bad_off":
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF + len(d) + 0x10000, len(d))
    elif kind == "fat_off_in_table":
        out = fat(bytes(d), 0xCAFEBABE, cputype, 8, len(d))
    elif kind == "fat_size_overflow":
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF, 0xFFFFFFFF)
    elif kind == "fat_unaligned":  # slice 0x800 off the page grid, data really placed there
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF + 0x800, len(d))[:FAT_OFF] + b"\0" * 0x800 + bytes(d)
    elif kind == "fat_count_huge":
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF, len(d), count=1000)
    elif kind == "fat_seg_beyond_slice":  # slice ends inside __DATA, file itself is long enough
        out = fat(bytes(d), 0xCAFEBABE, cputype, FAT_OFF, seg(d, data)[2] + 0x100)
    else:
        raise SystemExit("unknown kind " + kind)
    open(dst, "wb").write(out)


main()
