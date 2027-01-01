# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""Writes the load files of check_omf.c and check_dispatch.c into the folder given."""

import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from omf_write import interseg, literal, reloc, reserve, segment, super_record

out = Path(sys.argv[1])

# Distinct absolute origins make the relocation expectations independent of allocation order.
data = bytearray(32)
data[15:17] = bytes.fromhex("06 00")
data[17:19] = bytes.fromhex("07 00")
data[19:22] = bytes.fromhex("08 00 02")
data[22:24] = bytes.fromhex("09 00")
data[24:26] = bytes.fromhex("0a 00")
data[26:29] = bytes.fromhex("0b 00 00")
parts = [
	segment(1, "code", 44, [
		literal(data), reserve(8),
		reloc(0, 0x12, 3), interseg(3, 4, 2, 3),
		reloc(6, 0x19, 2, compressed=True), interseg(8, 5, 2, 3, compressed=True),
		reloc(11, 0x1B, 2, -16), reloc(13, 0x18, 2, 1),
		super_record(0, [15]), super_record(1, [26]), super_record(2, [19]),
		super_record(15, [22]), super_record(27, [24]),
	], origin=0x024000, entry=3, resspc=4),
	segment(2, "data", 32, [literal(b"\xac" * 32)], kind=1, origin=0x037100, align=256),
	segment(3, "dpstack", 768, [literal(b"DP"), reserve(766)], kind=0x12, origin=0x1000),
	segment(4, "init", 1, [literal(b"\x6b")], kind=0x10, origin=0x045000),
	segment(5, "dyn", 1, [literal(b"\x6b")], kind=0x8000, origin=0x058000),
	segment(6, "jump", 26, [
		literal(bytes.fromhex("00 00 00 00 00 00 00 00 00 00 01 00 05 00 00 00 00 00 22 00 00 e1 00 00 00 00"))
	], kind=2, origin=0x059000),
	segment(7, "skip", 1, [literal(b"\xfe")], kind=0x0201),
	segment(8, "bank", 4, [literal(b"BANK")], kind=0x0801, origin=0x06, align=256),
	segment(9, "bankrelative", 4, [literal(b"RELA")], kind=0x0101, origin=0x3200, align=256),
]
(out / "all-records.omf").write_bytes(b"".join(parts))
(out / "version1.omf").write_bytes(segment(
	1, "legacy", 3, [literal(b"\x42\xa0\x6b")], origin=0x026000, version=1))
(out / "express.omf").write_bytes(
	segment(1, "~ExpressLoad", 4, [literal(b"meta")], kind=0x8001)
	+ segment(2, "main", 1, [literal(b"\x6b")], origin=0x036000))
(out / "external.omf").write_bytes(segment(
	1, "external", 3, [literal(b"\x00\x00\x01"), super_record(3, [0])]))

(out / "v2-flags.omf").write_bytes(
	segment(1, "code", 1, [literal(b"\xdb")], kind=0x00e0, origin=0x028000)
	+ segment(2, "data", 1, [literal(b"V")], kind=0x40e1))

legacy_code = segment(1, "legacy", 1, [literal(b"\xdb")], origin=0x028000, version=1)
legacy_data = segment(2, "data", 1, [literal(b"L")], kind=0x4001, version=1)
(out / "v1-padding.omf").write_bytes(legacy_code[:-2] + b"\x12\xf2" + legacy_data)
(out / "v1-short.omf").write_bytes(legacy_code + legacy_data.rstrip(b"\0") + b"\0")

padded = segment(1, "code", 1, [literal(b"\xdb")], origin=0x028000)
padded += b"\x12\xf2"
padded[:4] = len(padded).to_bytes(4, "little")
(out / "v2-padding.omf").write_bytes(padded + segment(2, "data", 1, [literal(b"R")], kind=1))

# Exact placement puts the second DP/stack segment in memory first.
(out / "multiple-dp.omf").write_bytes(
	segment(1, "code", 1, [literal(b"\xdb")], origin=0x028000)
	+ segment(2, "first", 512, [literal(b"D"), reserve(511)], kind=0x12)
	+ segment(3, "second", 256, [literal(b"S"), reserve(255)], kind=0x12, origin=0x4000))

# Two initialization segments, with a pathname table between them, before the program
(out / "startup.omf").write_bytes(
	segment(1, "init1", 1, [literal(b"\x6b")], kind=0x10, origin=0x027000)
	+ segment(2, "path", 16, [literal(bytes.fromhex("01 00 00 00 00 00 00 00 00 00 03 61 62 63 00 00"))],
		kind=4, origin=0x028000)
	+ segment(3, "init2", 1, [literal(b"\x6b")], kind=0x10, origin=0x029000)
	+ segment(4, "run", 2, [literal(b"\x18\xdb")], origin=0x02a000, entry=1))

# A program that calls a dynamic segment through the jump table twice: JSL $059012, JSL $059012, STP. The segment is INY, RTL.
(out / "dynamic.omf").write_bytes(
	segment(1, "main", 9, [literal(bytes.fromhex("22 12 90 05 22 12 90 05 db"))], origin=0x02a000)
	+ segment(2, "jump", 26, [
		literal(bytes.fromhex("00 00 00 00 00 00 00 00 00 00 01 00 03 00 00 00 00 00 22 00 00 e1 00 00 00 00"))
	], kind=2, origin=0x059000)
	+ segment(3, "dynamic", 2, [literal(b"\xc8\x6b")], kind=0x8000, origin=0x058000))
