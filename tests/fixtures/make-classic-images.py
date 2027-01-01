#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""Small classic Macintosh disk images for the disk image tests.

Usage: make-classic-images.py <output dir>

mfs.dsk       an MFS volume "MFS Test" with a file that has a data fork and a resource fork, and "Big Fork",
              whose resource fork is larger than a Linux extended attribute (64 KiB) can be
mfs.image     the same volume
mfs.img       the same volume
mfs.dc42      the same volume in a Disk Copy 4.2 image
ndif.img.bin  the same volume in a Disk Copy 6 (NDIF) image in MacBinary, one stored chunk
kencode.img.bin  the same with a chunk marked as KenCode compressed, which is not read
pc.img        a PC floppy's boot sector: no Macintosh volume
"""
import struct
import sys
from pathlib import Path

SECTOR = 512
MDB = 2 * SECTOR
ALLOCATION_MAP = MDB + 64
DIRECTORY_START, DIRECTORY_BLOCKS = 4, 4
# A 400K disk: 800 sectors, allocation blocks of two. The allocation map (12 bits a block) has to end before
# the file directory.
ALLOCATION_BLOCK = 2 * SECTOR
ALLOCATION_START, ALLOCATION_BLOCKS = 8, (800 - 8) // 2
DATE = 2082844800 + 946684800  # 2000-01-01, in seconds since 1904
DATA = b"classic data fork\n" * 40
RESOURCE = b"classic resource fork\n" * 30
BIG_RESOURCE_DATA = bytes(range(256)) * 300  # 76800 bytes: resource 'TEST' 128 of "Big Fork"


def resource_fork(data, kind=b"TEST"):
    """A resource fork with one resource, number 128, without a name (Inside Macintosh: More Toolbox, 1-121)."""
    body = struct.pack(">I", len(data)) + data
    # header copy, next map, file reference, attributes, offsets of the type list and the name list; then the type
    # list (count - 1, type, resources - 1, offset of the references) and the one reference
    map_length = 28 + 2 + 8 + 12
    header = struct.pack(">IIII", 256, 256 + len(body), len(body), map_length)
    resource_map = (header + bytes(8) + struct.pack(">HH", 28, map_length)
                    + struct.pack(">H4sHH", 0, kind, 0, 10) + struct.pack(">hhII", 128, -1, 0, 0))
    return header + bytes(240) + body + resource_map


def volume():
    image = bytearray(800 * SECTOR)

    def put(offset, fmt, *values):
        struct.pack_into(">" + fmt, image, offset, *values)

    def allocate(block, following):
        index = block - 2
        offset = ALLOCATION_MAP + index // 2 * 3
        if index % 2 == 0:
            image[offset] = following >> 4
            image[offset + 1] = (image[offset + 1] & 0x0f) | (following & 0x0f) << 4
        else:
            image[offset + 1] = (image[offset + 1] & 0xf0) | following >> 8
            image[offset + 2] = following & 0xff

    blocks = {}
    block = 2
    big = resource_fork(BIG_RESOURCE_DATA)
    for fork, content in (("data", DATA), ("resource", RESOURCE), ("big", big)):
        count = (len(content) + ALLOCATION_BLOCK - 1) // ALLOCATION_BLOCK
        blocks[fork] = (block, count)
        for i in range(count):
            allocate(block + i, block + i + 1 if i + 1 < count else 1)
        start = ALLOCATION_START * SECTOR + (block - 2) * ALLOCATION_BLOCK
        image[start:start + len(content)] = content
        block += count

    name = b"MFS Test"
    # drSigWord, drCrDate, drLsBkUp, drAtrb, drNmFls, drDirSt, drBlLen, drNmAlBlks, drAlBlkSiz,
    # drClpSiz, drAlBlSt, drNxtFNum, drFreeBks, drVN
    put(MDB, "HIIHHHHHIIHIHB", 0xd2d7, DATE, DATE, 0, 2, DIRECTORY_START, DIRECTORY_BLOCKS,
        ALLOCATION_BLOCKS, ALLOCATION_BLOCK, ALLOCATION_BLOCK, ALLOCATION_START, 20, ALLOCATION_BLOCKS - (block - 2), len(name))
    image[MDB + 37:MDB + 37 + len(name)] = name

    entry = DIRECTORY_START * SECTOR
    file_name = b"Read Me"
    image[entry] = 0x80
    image[entry + 2:entry + 10] = b"TEXTttxt"
    put(entry + 18, "IHIIHIIII", 16,
        blocks["data"][0], len(DATA), blocks["data"][1] * ALLOCATION_BLOCK,
        blocks["resource"][0], len(RESOURCE), blocks["resource"][1] * ALLOCATION_BLOCK,
        DATE, DATE)
    image[entry + 50] = len(file_name)
    image[entry + 51:entry + 51 + len(file_name)] = file_name

    # the next entry starts at the following even offset
    entry += (51 + len(file_name) + 1) & ~1
    file_name = b"Big Fork"
    image[entry] = 0x80
    image[entry + 2:entry + 10] = b"APPLttxt"
    put(entry + 18, "IHIIHIIII", 17, 0, 0, 0,
        blocks["big"][0], len(big), blocks["big"][1] * ALLOCATION_BLOCK, DATE, DATE)
    image[entry + 50] = len(file_name)
    image[entry + 51:entry + 51 + len(file_name)] = file_name
    return bytes(image)


def disk_copy_42(disk, name):
    """A Disk Copy 4.2 image without tags: an 84-byte header before the sectors."""
    checksum = 0
    for (word,) in struct.iter_unpack(">H", disk):
        checksum = (checksum + word) & 0xffffffff
        checksum = (checksum >> 1 | checksum << 31) & 0xffffffff
    header = bytearray(84)
    header[0] = len(name)
    header[1:1 + len(name)] = name
    # dataSize, tagSize, dataChecksum, tagChecksum, diskFormat (400K), formatByte, private
    struct.pack_into(">IIIIBBH", header, 64, len(disk), 0, checksum, 0, 0, 0x02, 0x0100)
    return bytes(header) + disk


def ndif_in_macbinary(disk, chunk_type=2):
    """The disk as the data fork of an NDIF image whose block map ('bcem' 128) has one stored chunk, in MacBinary."""
    sectors = len(disk) // SECTOR
    block_map = bytearray(128 + 2 * 12)
    struct.pack_into(">H", block_map, 0, 0x000b)  # version
    block_map[4:13] = b"\x08MFS Test"
    struct.pack_into(">II", block_map, 68, sectors, sectors)  # sectors, the longest chunk
    struct.pack_into(">I", block_map, 124, 2)  # entries
    # first sector (3 bytes) and type (2: stored) in one word, offset and length in the data fork; then the end marker
    struct.pack_into(">III", block_map, 128, chunk_type, 0, len(disk))
    struct.pack_into(">III", block_map, 140, sectors << 8 | 0xff, 0, 0)
    resource = resource_fork(bytes(block_map), b"bcem")

    header = bytearray(128)
    header[1:10] = b"\x08ndif.img"
    header[65:73] = b"rohdddsk"  # type and creator of a Disk Copy image
    struct.pack_into(">II", header, 83, len(disk), len(resource))
    header[102:106] = b"mBIN"
    header[122:124] = 130, 129

    def padded(fork):
        return fork + bytes(-len(fork) % 128)

    return bytes(header) + padded(disk) + padded(resource)


def pc_floppy():
    image = bytearray(1440 * 1024)
    image[0:11] = b"\xeb\x3c\x90MSDOS5.0"
    image[510:512] = b"\x55\xaa"
    return bytes(image)


def main(directory):
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    disk = volume()
    for suffix in ("dsk", "image", "img"):
        (directory / ("mfs." + suffix)).write_bytes(disk)
    (directory / "mfs.dc42").write_bytes(disk_copy_42(disk, b"MFS Test"))
    (directory / "ndif.img.bin").write_bytes(ndif_in_macbinary(disk))
    (directory / "kencode.img.bin").write_bytes(ndif_in_macbinary(disk, 0x80))
    (directory / "pc.img").write_bytes(pc_floppy())


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
