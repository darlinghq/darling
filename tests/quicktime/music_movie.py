#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Make the test movie with a music ('musi') track, and check a recording of it.

The movie is built from the QuickTime File Format and the QuickTime Music
Architecture: a tune header with the note requests of two parts and one sample
of music events, 5 s long at 600 units a second.

  music_movie.py make <movie.mov> [--resource]   a flattened movie, or (with
      --resource) sample data in the data fork and the movie atom in a 'moov'
      resource of the file
  music_movie.py check <recording.raw> [--rate R]   s16le mono capture
"""
import argparse
import math
import os
import struct
import sys

SCALE = 600
DURATION = 3000
# (start s, length s, MIDI pitch): the melody of part 0
NOTES = [(0.0, 0.5, 69.0), (1.0, 0.5, 76.0), (2.0, 0.5, 81.0), (3.0, 0.5, 69.5)]


def atom(kind, *parts):
    body = b"".join(parts)
    return struct.pack(">I4s", 8 + len(body), kind) + body


def words(*values):
    return struct.pack(">%dI" % len(values), *values)


def general(part, subtype, body):
    length = 2 + len(body) // 4
    return words(0xF0000000 | part << 16 | length) + body + words(0xC0000000 | subtype << 16 | length)


def note_request(part, gm):
    name = bytes(32)
    info = struct.pack(">BBhI", 0, 0, 4, 0x10000)
    return general(part, 1, info + bytes(4) + name + name + struct.pack(">ii", gm, gm))


def control(part, controller, value):
    return words(0x40000000 | part << 24 | controller << 16 | value & 0xFFFF)


def note(part, pitch, velocity, duration):
    return words(0x20000000 | part << 24 | (pitch - 32) << 18 | velocity << 11 | duration)


def xnote(part, pitch, velocity, duration):
    return words(0x90000000 | part << 16 | pitch, 0x80000000 | velocity << 22 | duration)


def rest(duration):
    return words(duration)


END = words(0x60000000)


def music():
    """The tune header and the music events: GM 81 (a square wave lead) plays
    the melody, then the standard drum kit one bass drum at 4 s."""
    header = note_request(0, 81) + note_request(1, 16385) + END
    events = control(0, 91, 0) + control(0, 7, 100 << 8) + control(0, 10, 0x180)
    events += note(0, 69, 100, 300) + rest(600)
    events += note(0, 76, 100, 300) + rest(600)
    events += note(0, 81, 100, 300) + rest(600)
    events += xnote(0, 69 * 256 + 128, 100, 300) + rest(600)
    events += note(1, 36, 127, 150) + rest(600) + END
    return header, events


def movie(chunk_offset):
    header, events = music()
    matrix = words(0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000)
    mvhd = atom(b"mvhd", words(0, 0, 0, SCALE, DURATION, 0x10000), struct.pack(">H", 0x100), bytes(10), matrix, bytes(24), words(2))
    tkhd = atom(b"tkhd", words(0xF, 0, 0, 1, 0, DURATION), bytes(8), struct.pack(">4H", 0, 0, 0x100, 0), matrix, bytes(8))
    mdhd = atom(b"mdhd", words(0, 0, 0, SCALE, DURATION, 0))
    hdlr = atom(b"hdlr", words(0), b"mhlrmusi", words(0, 0, 0), b"\0")
    dref = atom(b"dref", words(0, 1), atom(b"alis", words(1)))
    stbl = atom(b"stbl",
                atom(b"stsd", words(0, 1), atom(b"musi", bytes(6), struct.pack(">H", 1), words(0), header)),
                atom(b"stts", words(0, 1, 1, DURATION)),
                atom(b"stsc", words(0, 1, 1, 1, 1)),
                atom(b"stsz", words(0, len(events), 1)),
                atom(b"stco", words(0, 1, chunk_offset)))
    minf = atom(b"minf", atom(b"dinf", dref), stbl)
    return atom(b"moov", mvhd, atom(b"trak", tkhd, atom(b"mdia", mdhd, hdlr, minf))), events


def make(path, resource):
    if not resource:
        moov, events = movie(8)
        with open(path, "wb") as f:
            f.write(atom(b"mdat", events) + moov)
        return
    moov, events = movie(16)
    # resource fork: header, data at 256, map with one type and one resource (ID 128, no name)
    data = struct.pack(">I", len(moov)) + moov
    header = words(256, 256 + len(data), len(data), 50)
    refs = struct.pack(">hHI4x", 128, 0xFFFF, 0)
    types = struct.pack(">H4sHH", 0, b"moov", 0, 10)
    rmap = header + bytes(8) + struct.pack(">HH", 28, 50) + types + refs
    with open(path, "wb") as f:
        f.write(bytes(range(16)) + events)
    os.setxattr(path, "user.com.apple.ResourceFork", header.ljust(256, b"\0") + data + rmap)


def power(samples, rate, frequency):
    """Goertzel: the amplitude of one frequency."""
    coefficient = 2 * math.cos(2 * math.pi * frequency / rate)
    s1 = s2 = 0.0
    for x in samples:
        s1, s2 = x + coefficient * s1 - s2, s1
    return math.sqrt(max(s1 * s1 + s2 * s2 - coefficient * s1 * s2, 0)) * 2 / max(len(samples), 1)


def cents_off(samples, rate, expected):
    """How far the strongest fundamental of the two octaves around the expected
    frequency is from it, in cents."""
    return max(range(-1200, 1201, 10), key=lambda cents: power(samples, rate, expected * 2 ** (cents / 1200)))


def read(path):
    raw = open(path, "rb").read()
    return struct.unpack("<%dh" % (len(raw) // 2), raw[:len(raw) // 2 * 2])


def onset_of(samples, rate):
    block = rate // 200
    return next((i for i in range(0, len(samples), block) if max(map(abs, samples[i:i + block]), default=0) > 300), None)


def check_controls(path, rate):
    """From 1 s at twice the rate: E5 at once, A5 half a second later, then
    StopMovie at 0.9 s and volume 0 to the end."""
    samples = read(path)
    start = onset_of(samples, rate)
    if start is None:
        print("FAIL: the recording is silent")
        return 1
    failures = 0
    for when, pitch in ((0.0, 76.0), (0.5, 81.0)):
        expected = 440 * 2 ** ((pitch - 69) / 12)
        window = samples[start + int((when + 0.05) * rate):start + int((when + 0.22) * rate)]
        cents = cents_off(window, rate, expected)
        level = max(map(abs, window), default=0)
        ok = level > 500 and abs(cents) <= 30
        print("%s: note %.0f at %.1f s: level %d, off by %d cents" % ("ok" if ok else "FAIL", pitch, when, level, cents))
        failures += not ok
    rest = max(map(abs, samples[start + int(1.4 * rate):]), default=0)
    print("%s: after StopMovie and at volume 0: level %d" % ("ok" if rest < 300 else "FAIL", rest))
    failures += rest >= 300
    return 1 if failures else 0


def check(path, rate):
    samples = read(path)
    block = rate // 200
    loud = [max(map(abs, samples[i:i + block])) if samples[i:i + block] else 0 for i in range(0, len(samples), block)]
    onset = next((i for i, v in enumerate(loud) if v > 300), None)
    if onset is None:
        print("FAIL: the recording is silent")
        return 1
    start = onset * block
    # The first note starts with the output; later onsets are relative to it, so
    # a missing first note would shift every pitch.
    failures = 0
    for when, length, pitch in NOTES:
        expected = 440 * 2 ** ((pitch - 69) / 12)
        window = samples[start + int((when + 0.1) * rate):start + int((when + 0.4) * rate)]
        cents = cents_off(window, rate, expected)
        level = max(map(abs, window), default=0)
        gap = samples[start + int((when + 0.75) * rate):start + int((when + 0.95) * rate)]
        quiet = max(map(abs, gap), default=0)
        # the onset of this note, relative to the first one
        first = next((i for i in range(onset + int((when - 0.3) * 200) if when else onset, len(loud)) if loud[i] > level / 4), None)
        late = (first - onset) / 200 - when if first is not None else 99
        ok = level > 500 and quiet < level / 5 and abs(cents) <= 30 and abs(late) <= 0.08
        print("%s: note %.1f at %.1f s: level %d, off by %d cents, onset %+.3f s, gap level %d"
              % ("ok" if ok else "FAIL", pitch, when, level, cents, late, quiet))
        failures += not ok
    drum = samples[start + int(4.0 * rate) - rate // 20:start + int(4.3 * rate)]
    level = max(map(abs, drum), default=0)
    print("%s: drum at 4 s: level %d" % ("ok" if level > 1000 else "FAIL", level))
    failures += level <= 1000
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["make", "check"])
    parser.add_argument("path")
    parser.add_argument("--resource", action="store_true")
    parser.add_argument("--rate", type=int, default=44100)
    parser.add_argument("--mode", choices=["play", "controls"], default="play")
    args = parser.parse_args()
    if args.command == "make":
        make(args.path, args.resource)
        return 0
    return (check_controls if args.mode == "controls" else check)(args.path, args.rate)


if __name__ == "__main__":
    sys.exit(main())
