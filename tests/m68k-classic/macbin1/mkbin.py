# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# mkbin.py OUT NAME TYPE CREATOR DATAFILE FORKFILE: a MacBinary II file (the MacBinary II Standard's header, with its CRC)
import struct, sys

def crc(data):
	c = 0
	for byte in data:
		c ^= byte << 8
		for _ in range(8):
			c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
	return c

out, name, kind, creator, data_path, fork_path = sys.argv[1:]
data = open(data_path, "rb").read()
fork = open(fork_path, "rb").read()
h = bytearray(128)
h[1] = len(name)
h[2:2 + len(name)] = name.encode("mac_roman")
h[65:69] = kind.encode()
h[69:73] = creator.encode()
struct.pack_into(">II", h, 83, len(data), len(fork))
h[122] = h[123] = 129
struct.pack_into(">H", h, 124, crc(h[:124]))
pad = lambda b: b + bytes(-len(b) % 128)
open(out, "wb").write(bytes(h) + pad(data) + pad(fork))
