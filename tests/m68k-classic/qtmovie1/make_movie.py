#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes the movie of the qtmovie1 fixture: usage make_movie.py OUT. A data-fork movie (QuickTime File Format) of half a second:
a 'moov' atom with one PCM sound track, then an 'mdat' atom of silence. The movie time scale is 600 and the duration 300."""
import struct
import sys

MOVIE_SCALE, MOVIE_DURATION, FRAMES, RATE = 600, 300, 4000, 8000


def atom(kind, *parts):
    body = b"".join(parts)
    return struct.pack(">I4s", 8 + len(body), kind) + body


def longs(*values):
    return struct.pack(">%dI" % len(values), *values)


def movie(data_offset):
    mvhd = atom(b"mvhd", bytes(12), longs(MOVIE_SCALE, MOVIE_DURATION, 0x00010000), struct.pack(">H", 0x0100), bytes(74))
    tkhd = atom(b"tkhd", longs(1), bytes(16), longs(MOVIE_DURATION), bytes(60))
    mdhd = atom(b"mdhd", bytes(12), longs(RATE, FRAMES, 0))
    hdlr = atom(b"hdlr", bytes(4), b"mhlr", b"soun", bytes(13))
    dinf = atom(b"dinf", atom(b"dref", longs(0, 1), atom(b"alis", longs(1))))  # a self reference
    # version 0 sound description: data reference 1, one channel of 16 bits, the rate as a fixed-point number
    twos = atom(b"twos", bytes(6), struct.pack(">H", 1), bytes(8), struct.pack(">HH", 1, 16), bytes(4), longs(RATE << 16))
    stbl = atom(b"stbl",
                atom(b"stsd", longs(0, 1), twos),
                atom(b"stts", longs(0, 1, FRAMES, 1)),
                atom(b"stsc", longs(0, 1, 1, FRAMES, 1)),
                atom(b"stsz", longs(0, 2, FRAMES)),
                atom(b"stco", longs(0, 1, data_offset)))
    mdia = atom(b"mdia", mdhd, hdlr, atom(b"minf", dinf, stbl))
    return atom(b"moov", mvhd, atom(b"trak", tkhd, mdia))


head = movie(len(movie(0)) + 8)
with open(sys.argv[1], "wb") as f:
    f.write(head + atom(b"mdat", bytes(2 * FRAMES)))
