#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes the PICT of the copybits1 fixture: a version 2 picture of 32 by 32 pixels, a DirectBitsRect (opcode 0x009A) of 16 bits a pixel
packed with packType 3 (Inside Macintosh: Imaging With QuickDraw, "Pictures": rows of 16-bit units, each run a count byte and its
words), made of a red square (0, 0, 16, 16), a blue square (16, 16, 32, 32) on white, and the four text opcodes drawing an A at
successive recorded text locations.
Usage: mkpict.py OUT"""
import struct
import sys

RED, BLUE, WHITE = 0x7C00, 0x001F, 0x7FFF  # 16-bit pixels are 5 bits of each component, the top bit unused


def pack_row(words):
    """PackBits over 16-bit units: a run of equal words, else literals"""
    out = b""
    i = 0
    while i < len(words):
        j = i
        while j + 1 < len(words) and words[j + 1] == words[i] and j - i < 127:
            j += 1
        run = j - i + 1
        if run >= 2:
            out += struct.pack(">bH", 1 - run, words[i])
            i = j + 1
        else:
            k = i
            while k < len(words) and k - i < 128 and (k + 1 >= len(words) or words[k + 1] != words[k]):
                k += 1
            k = max(k, i + 1)
            out += struct.pack(">B", k - i - 1) + b"".join(struct.pack(">H", w) for w in words[i:k])
            i = k
    return out


rect = struct.pack(">4h", 0, 0, 32, 32)
rows = []
for y in range(32):
    words = [WHITE] * 32
    for x in range(32):
        if y < 16 and x < 16:
            words[x] = RED
        elif y >= 16 and x >= 16:
            words[x] = BLUE
    if y == 8:  # a row with literal runs too: alternating red and white words
        words = [RED if x % 2 == 0 else WHITE for x in range(16)] + [WHITE] * 16
    rows.append(pack_row(words))
body = struct.pack(">HH", 0x0011, 0x02FF)
body += struct.pack(">H", 0x0C00) + struct.pack(">hH", -2, 0) + struct.pack(">II", 0x00480000, 0x00480000) + rect + struct.pack(">I", 0)
body += struct.pack(">HH", 0x0001, 10) + rect
body += struct.pack(">HI", 0x009A, 0x000000FF)
body += struct.pack(">H", 0x8000 | 64) + rect + struct.pack(">HHIII", 0, 3, 0, 0x00480000, 0x00480000)
body += struct.pack(">HHHHIII", 16, 16, 3, 5, 0, 0, 0) + rect + rect + struct.pack(">H", 0)
for r in rows:
    body += struct.pack(">B", len(r)) + r


def opcode(code, payload=b""):
    """Append a word-aligned version 2 PICT opcode."""
    global body
    if (10 + len(body)) & 1:
        body += b"\0"
    body += struct.pack(">H", code) + payload


opcode(0x0003, struct.pack(">h", 0))       # TxFont: system font
opcode(0x0004, b"\0")                     # TxFace: plain
opcode(0x0005, struct.pack(">h", 1))       # TxMode: srcOr
opcode(0x000D, struct.pack(">h", 12))      # TxSize: 12 points
opcode(0x0028, struct.pack(">hhB1s", 13, 1, 1, b"A"))   # LongText: text location (h=1, v=13)
opcode(0x0029, struct.pack(">BB1s", 8, 1, b"A"))        # DHText: (h=9, v=13)
opcode(0x002A, struct.pack(">BB1s", 14, 1, b"A"))       # DVText: (h=9, v=27)
opcode(0x002B, struct.pack(">BBB1s", 8, 2, 1, b"A"))    # DHDVText: (h=17, v=29)
opcode(0x00FF)
pic = struct.pack(">H", len(body) + 10 & 0xFFFF) + rect + body
if len(pic) % 2:
    pic += b"\0"
open(sys.argv[1], "wb").write(pic)
