#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes a movie of the qtplay1 fixture: usage make_movie.py OUT rle|cvid. A data-fork movie (QuickTime File Format) of one
video track of 64 x 48 pixels and half a second: a red picture, then, from the middle, a green one. 'rle ' is Animation at 8 bits
with its own color table, 'cvid' is Cinepak with one codebook entry. The movie time scale is 600 and the duration 300. Frame
formats: see src/frameworks/QuickTime/src/qt_video.c."""
import struct
import sys

WIDTH, HEIGHT, SCALE, DURATION = 64, 48, 600, 300


def atom(kind, *parts):
    body = b"".join(parts)
    return struct.pack(">I4s", 8 + len(body), kind) + body


def longs(*values):
    return struct.pack(">%dI" % len(values), *values)


def rle_frame(index):
    lines = b""
    for _ in range(HEIGHT):
        # skip byte 1 (nothing), a repeat of -(WIDTH / 4) groups of the index, end of line
        lines += bytes([1, 256 - WIDTH // 4]) + bytes([index] * 4) + b"\xff"
    body = struct.pack(">H", 0) + lines + b"\0"
    return struct.pack(">I", 4 + len(body)) + body


def chunk(kind, data):
    return struct.pack(">HH", kind, 4 + len(data)) + data


def cvid_frame(y, u, v):
    # V1 codebook with one entry, and all blocks V1 with index 0
    book = chunk(0x2200, bytes([y, y, y, y, u & 0xFF, v & 0xFF]))
    vectors = chunk(0x3200, bytes(WIDTH // 4 * HEIGHT // 4))
    strip_body = book + vectors
    strip = struct.pack(">HHHHHH", 0x1000, 12 + len(strip_body), 0, 0, HEIGHT, WIDTH) + strip_body
    head = struct.pack(">HHH", WIDTH, HEIGHT, 1)
    length = 10 + len(strip)
    return bytes([0]) + length.to_bytes(3, "big") + head + strip


def description(codec):
    depth, table = (8, 0) if codec == b"rle " else (24, 0xFFFF)
    colors = b""
    if codec == b"rle ":
        entries = [(0, 0xFFFF, 0, 0), (1, 0, 0xFFFF, 0)]
        colors = struct.pack(">IHH", 0, 0, len(entries) - 1) + b"".join(struct.pack(">HHHH", *e) for e in entries)
    body = (bytes(6) + struct.pack(">H", 1) + struct.pack(">HH4sII", 0, 0, b"test", 0, 0) +
            struct.pack(">HHIIIH", WIDTH, HEIGHT, 72 << 16, 72 << 16, 0, 1) + bytes(32) +
            struct.pack(">HH", depth, table) + colors)
    return struct.pack(">I4s", 8 + len(body), codec) + body


def movie(codec, frames, data_offset):
    mvhd = atom(b"mvhd", bytes(12), longs(SCALE, DURATION, 0x00010000), struct.pack(">H", 0x0100), bytes(74))
    tkhd = atom(b"tkhd", longs(1), bytes(16), longs(DURATION), bytes(52), longs(WIDTH << 16, HEIGHT << 16))
    mdhd = atom(b"mdhd", bytes(12), longs(SCALE, DURATION, 0))
    hdlr = atom(b"hdlr", bytes(4), b"mhlr", b"vide", bytes(13))
    dinf = atom(b"dinf", atom(b"dref", longs(0, 1), atom(b"alis", longs(1))))
    offsets = [data_offset, data_offset + len(frames[0])]
    stbl = atom(b"stbl",
                atom(b"stsd", longs(0, 1), description(codec)),
                atom(b"stts", longs(0, 1, 2, DURATION // 2)),
                atom(b"stsc", longs(0, 1, 1, 1, 1)),
                atom(b"stsz", longs(0, 0, 2, len(frames[0]), len(frames[1]))),
                atom(b"stco", longs(0, 2, *offsets)))
    mdia = atom(b"mdia", mdhd, hdlr, atom(b"minf", dinf, stbl))
    return atom(b"moov", mvhd, atom(b"trak", tkhd, mdia))


codec = b"rle " if sys.argv[2] == "rle" else b"cvid"
if codec == b"rle ":
    frames = [rle_frame(0), rle_frame(1)]
else:
    # R = Y + 2V, G = Y - U / 2 - V, B = Y + 2U
    frames = [cvid_frame(73, -36, 91), cvid_frame(146, -73, -73)]
head = movie(codec, frames, len(movie(codec, frames, 0)) + 8)
with open(sys.argv[1], "wb") as f:
    f.write(head + atom(b"mdat", *frames))
