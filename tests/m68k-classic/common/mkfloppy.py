#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes a MOOF image of a 3.5-inch disk from a description of what each track holds, damage included.

Written from the public MOOF 1.0 description and from Inside Macintosh volume II, "The Disk Driver" (sectors, tags). A track is a list of
sectors in the order in which they pass the head; the image is not checked against anything, so that a track can hold what a disk can hold.
"""
import struct
import zlib

GCR_800K, MFM_1440K = 2, 3
CODES = bytes.fromhex("96979a9b9d9e9fa6a7abacadaeafb2b3b4b5b6b7b9babbbcbdbebfcbcdcecfd3"
                      "d6d7d9dadbdcdddedfe5e6e7e9eaebecedeeeff2f3f4f5f6f7f9fafbfcfdfeff")


def sectors_of(kind, cylinder):
    return 18 if kind == MFM_1440K else 12 - cylinder // 16


class Sector:
    """One address field and the data field after it. The numbers are those that the address field says."""

    def __init__(self, cylinder, side, number, data, tags=bytes(12), bad_address=False, bad_data=False, no_data=False):
        self.cylinder, self.side, self.number, self.data, self.tags = cylinder, side, number, data, tags
        self.bad_address, self.bad_data, self.no_data = bad_address, bad_data, no_data


def bits(data):
    return "".join("{:08b}".format(byte) for byte in data)


def symbols(group):
    """Three bytes (or the last two) as disk symbols: the upper two bits of each together, then the lower six of each."""
    upper = sum((byte >> 6) << (4 - 2 * i) for i, byte in enumerate(group))
    return bytes([CODES[upper]] + [CODES[byte & 63] for byte in group])


def gcr_data(payload, damaged):
    wire, sums = bytearray(), [0, 0, 0]
    for at in range(0, len(payload), 3):
        carry = sums[2] >> 7
        sums[2] = (sums[2] << 1 | carry) & 255
        group = bytearray()
        for i, byte in enumerate(payload[at:at + 3]):
            group.append(byte ^ sums[(i + 2) % 3])
            total = sums[i] + byte + carry
            sums[i], carry = total & 255, total >> 8
        wire += symbols(group)
    return bytes(wire) + symbols([sums[0], sums[1], sums[2] ^ damaged])


def gcr_track(sectors):
    sync, out = "1111111100", ""
    for s in sectors:
        fields = [s.cylinder & 63, s.number, s.cylinder >> 6 | s.side << 5, 0x22]
        check = fields[0] ^ fields[1] ^ fields[2] ^ fields[3] ^ s.bad_address
        out += sync * 13 + bits(b"\xd5\xaa\x96" + bytes(CODES[f] for f in fields + [check]) + b"\xde\xaa\xff") + sync * 7
        if not s.no_data:
            out += bits(b"\xd5\xaa\xad" + bytes([CODES[s.number]]) + gcr_data(s.tags + s.data, s.bad_data) + b"\xde\xaa\xff")
    return out


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = (crc << 1 ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


class Mfm:
    def __init__(self):
        self.out, self.last = [], "0"

    def put(self, data):
        for bit in bits(data):
            self.out.append(("1" if self.last == bit == "0" else "0") + bit)
            self.last = bit

    def field(self, data, damaged):
        self.put(bytes(12))
        self.out.append("0100010010001001" * 3)
        self.last = "1"
        self.put(data + struct.pack(">H", crc16(b"\xa1\xa1\xa1" + data) ^ damaged))


def mfm_track(sectors):
    mfm = Mfm()
    for s in sectors:
        mfm.put(b"\x4e" * 84)
        mfm.field(bytes([0xFE, s.cylinder, s.side, s.number, 2]), s.bad_address)
        mfm.put(b"\x4e" * 22)
        if not s.no_data:
            mfm.field(b"\xfb" + s.data, s.bad_data)
    return "".join(mfm.out)


def image(kind, track):
    """track(cylinder, side) gives the list of sectors, or None for a side on which nothing is recorded."""
    info = struct.pack("<BBBBB32sBHH", 1, kind, 1, 1, 8 if kind == MFM_1440K else 16, b"mkfloppy.py".ljust(32), 0, 0, 0).ljust(60, b"\0")
    entries, data, slots, largest = b"", b"", bytearray(b"\xff" * 160), 0
    for cylinder in range(80):
        for side in range(2):
            sectors = track(cylinder, side)
            if sectors is None:
                continue
            cells = (mfm_track if kind == MFM_1440K else gcr_track)(sectors)
            packed = int(cells.ljust(-(-len(cells) // 8) * 8, "0"), 2).to_bytes(-(-len(cells) // 8), "big")
            blocks = -(-len(packed) // 512)
            slots[cylinder * 2 + side] = len(entries) // 8
            entries += struct.pack("<HHI", 3 + len(data) // 512, blocks, len(cells))
            data += packed.ljust(blocks * 512, b"\0")
            largest = max(largest, blocks)
    info = info[:38] + struct.pack("<H", largest) + info[40:]
    tracks = entries.ljust(1280, b"\0") + data
    body = b"".join(name + struct.pack("<I", len(chunk)) + chunk for name, chunk in ((b"INFO", info), (b"TMAP", bytes(slots)), (b"TRKS", tracks)))
    return b"MOOF\xff\n\r\n" + struct.pack("<I", zlib.crc32(body)) + body


def empty_mfs(name):
    """The first blocks of an empty MFS volume (Inside Macintosh volume II, "The File Manager"): directory in block 4, no files."""
    mdb = struct.pack(">HLLHHHHHLLHLHB", 0xD2D7, 0, 0, 0, 0, 4, 1, 30, 512, 512, 8, 16, 30, len(name)) + name
    return {2: mdb.ljust(512, b"\0")}
