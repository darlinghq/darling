#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Make the test movies with a sound track, and check a recording of them.

The movies are built from the QuickTime File Format (Sound Media): one sound
track of uncompressed samples at 600 movie units a second.

  edits: 8-bit 'twos' mono at 11127.27 Hz (the rate of Macintosh sound
      hardware), whose media is 1 s of 440 Hz, 1 s of 660 Hz and 1 s of
      880 Hz. Its edit list plays the first second, then 0.5 s of nothing,
      then the third second: 440 Hz, silence, 880 Hz; 660 Hz is never heard.
  stereo: 16-bit 'sowt' stereo at 22050 Hz, 1.5 s of 550 Hz on the left
      channel and silence on the right, as older movies give it with a sample
      size of 1 in the sample size table.

  sound_movie.py make <movie.mov> edits|stereo
  sound_movie.py check <recording.raw> edits|stereo [--rate R]   s16le mono
"""
import argparse
import math
import struct
import sys

SCALE = 600


def atom(kind, *parts):
    body = b"".join(parts)
    return struct.pack(">I4s", 8 + len(body), kind) + body


def words(*values):
    return struct.pack(">%dI" % len(values), *values)


def tone(frequency, seconds, rate, amplitude):
    n = int(round(seconds * rate))
    return [amplitude * math.sin(2 * math.pi * frequency * i / rate) for i in range(n)]


def samples(kind):
    """(format, channels, bits, 16.16 rate, time scale, sample bytes, stsz size, edits)"""
    if kind == "edits":
        rate = 0x2B7745D1  # 11127.27 Hz
        scale = rate >> 16
        wave = tone(440, 1, scale, 0.6) + tone(660, 1, scale, 0.6) + tone(880, 1, scale, 0.6)
        data = bytes((int(round(v * 127)) & 0xFF) for v in wave)
        # (movie duration, media time): 1 s of media 0, 0.5 s empty, 1 s of media at 2 s
        edits = [(SCALE, 0), (SCALE // 2, -1), (SCALE, 2 * scale)]
        return b"twos", 1, 8, rate, scale, data, 1, edits
    rate = 22050 << 16
    scale = 22050
    wave = tone(550, 1.5, scale, 0.6)
    data = b"".join(struct.pack("<hh", int(round(v * 32767)), 0) for v in wave)
    return b"sowt", 2, 16, rate, scale, data, 1, None


def movie(kind, chunk_offset):
    fmt, channels, bits, rate, scale, data, stsz_size, edits = samples(kind)
    frames = len(data) // (channels * bits // 8)
    media_seconds = frames / scale
    duration = sum(d for d, _ in edits) if edits else int(round(media_seconds * SCALE))
    matrix = words(0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000)
    mvhd = atom(b"mvhd", words(0, 0, 0, SCALE, duration, 0x10000), struct.pack(">H", 0x100), bytes(10), matrix, bytes(24), words(2))
    tkhd = atom(b"tkhd", words(0xF, 0, 0, 1, 0, duration), bytes(8), struct.pack(">4H", 0, 0, 0x100, 0), matrix, bytes(8))
    parts = [tkhd]
    if edits:
        parts.append(atom(b"edts", atom(b"elst", words(0, len(edits)),
                                        b"".join(struct.pack(">IiI", d, m, 0x10000) for d, m in edits))))
    mdhd = atom(b"mdhd", words(0, 0, 0, scale, frames, 0))
    hdlr = atom(b"hdlr", words(0), b"mhlrsoun", words(0, 0, 0), b"\0")
    dref = atom(b"dref", words(0, 1), atom(b"alis", words(1)))
    # version 0 sound description; the vendor is set, as movies made by Apple's tools have it
    description = atom(fmt, bytes(6), struct.pack(">HHH", 1, 0, 0), b"appl",
                       struct.pack(">HHhhI", channels, bits, 0, 0, rate))
    stbl = atom(b"stbl",
                atom(b"stsd", words(0, 1), description),
                atom(b"stts", words(0, 1, frames, 1)),
                atom(b"stsc", words(0, 1, 1, frames, 1)),
                atom(b"stsz", words(0, stsz_size, frames)),
                atom(b"stco", words(0, 1, chunk_offset)))
    smhd = atom(b"smhd", words(0, 0))
    minf = atom(b"minf", smhd, atom(b"dinf", dref), stbl)
    parts.append(atom(b"mdia", mdhd, hdlr, minf))
    return atom(b"moov", mvhd, atom(b"trak", *parts)), data, duration


def make(path, kind):
    moov, data, _ = movie(kind, 8)
    with open(path, "wb") as f:
        f.write(atom(b"mdat", data) + moov)


def power(samples, rate, frequency):
    """Goertzel: the amplitude of one frequency."""
    coefficient = 2 * math.cos(2 * math.pi * frequency / rate)
    s1 = s2 = 0.0
    for x in samples:
        s1, s2 = x + coefficient * s1 - s2, s1
    return math.sqrt(max(s1 * s1 + s2 * s2 - coefficient * s1 * s2, 0)) * 2 / max(len(samples), 1)


def read(path):
    raw = open(path, "rb").read()
    return struct.unpack("<%dh" % (len(raw) // 2), raw[:len(raw) // 2 * 2])


def onset_of(samples, rate):
    block = rate // 200
    return next((i for i in range(0, len(samples), block) if max(map(abs, samples[i:i + block]), default=0) > 1000), None)


def check(path, kind, rate):
    samples = read(path)
    start = onset_of(samples, rate)
    if start is None:
        print("FAIL: the recording is silent")
        return 1
    if kind == "edits":
        # (from s, to s, frequency heard or None for silence)
        expect = [(0.1, 0.9, 440), (1.1, 1.4, None), (1.6, 2.4, 880), (2.7, 3.2, None)]
        absent = 660
    else:
        # the left channel alone, mixed to mono by the capture
        expect = [(0.1, 1.4, 550), (1.7, 2.2, None)]
        absent = None
    failures = 0
    for begin, end, frequency in expect:
        window = samples[start + int(begin * rate):start + int(end * rate)]
        level = max(map(abs, window), default=0)
        if frequency is None:
            ok = level < 300
            print("%s: silence from %.1f to %.1f s: level %d" % ("ok" if ok else "FAIL", begin, end, level))
        else:
            strength = power(window, rate, frequency)
            others = [power(window, rate, f) for f in (330, 440, 550, 660, 880, 1100) if f != frequency]
            ok = level > 2000 and strength > 4 * max(others)
            print("%s: %d Hz from %.1f to %.1f s: level %d, %.0f against at most %.0f elsewhere"
                  % ("ok" if ok else "FAIL", frequency, begin, end, level, strength, max(others)))
        failures += not ok
    if absent:
        heard = power(samples[start:start + int(3 * rate)], rate, absent)
        loudest = power(samples[start:start + int(rate)], rate, 440)
        ok = heard < loudest / 10
        print("%s: %d Hz (cut by the edit list) not heard: %.0f against %.0f" % ("ok" if ok else "FAIL", absent, heard, loudest))
        failures += not ok
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["make", "check"])
    parser.add_argument("path")
    parser.add_argument("kind", choices=["edits", "stereo"])
    parser.add_argument("--rate", type=int, default=44100)
    args = parser.parse_args()
    if args.command == "make":
        make(args.path, args.kind)
        return 0
    return check(args.path, args.kind, args.rate)


if __name__ == "__main__":
    sys.exit(main())
