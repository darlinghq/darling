# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The compressed resources of the dcmp1 fixture, with the header https://formats.kaitai.io/compressed_resource/ describes: pack.py DIR
import struct, sys
d = sys.argv[1]

def rle(data):
	out = bytearray()
	i = 0
	while i < len(data):
		n = 1
		while i + n < len(data) and n < 255 and data[i + n] == data[i]:
			n += 1
		out += bytes((n, data[i]))
		i += n
	return bytes(out)

def type8(data, dcmp, kind=8):
	return struct.pack(">IHBBIBBhH", 0xA89F6572, 18, kind, 1, len(data), 128, 0, dcmp, 0) + rle(data)

def type9(data, dcmp, key):
	return struct.pack(">IHBBIh4s", 0xA89F6572, 18, 9, 1, len(data), dcmp, bytes((key, 0, 0, 0))) + bytes(b ^ key for b in data)

text = b"ABCD" + b"x" * 300
files = {"test128": type8(text, 128), "test129": type9(b"NINE9999", 129, 0x5A), "test130": type8(text, 999),
	"test131": type8(text, 128, kind=7),
	"test132": type8(text, 128)[:8] + struct.pack(">I", 0x1000000) + type8(text, 128)[12:],
	"test133": type8(text, 130), "dcmp130z": type8(open(d + "/dcmp8.bin", "rb").read(), 130), "code2z": type8(open(d + "/code2.bin", "rb").read(), 128)}
# the resources of the stress loop: long, so that unpacking takes a while
files["stress"] = type8(b"ABCD" + b"x" * 32764, 128)
for name, data in files.items():
	open("%s/%s" % (d, name), "wb").write(data)
