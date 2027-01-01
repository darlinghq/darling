# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""Writes the segments and records of a load file in the object module format."""

import struct

SEGMENT_LIMIT = 0x1000000


def le(number, size):
	return number.to_bytes(size, "little")


def literal(data):
	return b"\xf2" + le(len(data), 4) + data


def reserve(size):
	return b"\xf1" + le(size, 4)


def reloc(patch, target, width, shift=0, compressed=False):
	size = 2 if compressed else 4
	return bytes((0xF5 if compressed else 0xE2, width, shift & 255)) + le(patch, size) + le(target, size)


def interseg(patch, target, segment, width, shift=0, file=1, compressed=False):
	size = 2 if compressed else 4
	if compressed and file != 1:
		raise ValueError("compressed intersegment records must target file 1")
	reference = le(segment, 1) if compressed else le(file, 2) + le(segment, 2)
	return (bytes((0xF6 if compressed else 0xE3, width, shift & 255))
		+ le(patch, size) + reference + le(target, size))


def super_record(kind, offsets):
	"""Encode sorted offsets using the SUPER page-count records."""
	pages = {}
	for address in sorted(set(offsets)):
		if not 0 <= address < 65536:
			raise ValueError("SUPER patch offsets are 16-bit")
		page, within = divmod(address, 256)
		pages.setdefault(page, []).append(within)
	if not pages or not 0 <= kind <= 37:
		raise ValueError("SUPER requires at least one patch and a valid kind")
	data = bytearray([kind])
	page = 0
	for target, values in pages.items():
		while target > page:
			step = min(target - page, 127)
			page += step
			data.append(128 + step)
		if len(values) > 128:
			raise ValueError("SUPER permits at most 128 patches per page")
		data.extend((len(values) - 1, *values))
		page += 1
	return b"\xf7" + le(len(data), 4) + data


def segment(number, name, size, records, *, kind=0, origin=0, align=0,
		bank_size=None, entry=0, resspc=0, version=2, revision=0):
	# GS/OS Reference, Appendix F, Segment Header and Segment Body.
	name = name.encode("ascii")
	if len(name) > 255 or version not in (1, 2):
		raise ValueError("invalid name or OMF version")
	if not 1 <= number <= 65535 or not 0 <= resspc <= size <= SEGMENT_LIMIT:
		raise ValueError("invalid segment number or size")
	header = bytearray(44)
	if bank_size is None:
		bank_size = 0x10000 if (kind & 31) in (0, 0x10) else 0
	struct.pack_into("<II", header, 4, resspc, size)
	header[14:16] = bytes((4, version))
	struct.pack_into("<I", header, 16, bank_size)
	# GUESS: use the same legacy v1 header layout as the reader.
	if version == 1:
		if kind & 0x1FE0:
			raise ValueError("legacy header cannot encode these KIND bits")
		header[12] = (kind & 31) | ((kind >> 8) & 0xE0)
	else:
		struct.pack_into("<H", header, 20, kind)
		# GUESS: match the reader on the revision byte location.
		header[33] = revision
	struct.pack_into("<II", header, 24, origin, align)
	struct.pack_into("<HIHH", header, 34, number, entry, 44, 55 + len(name))
	result = header + b"\0" * 10 + bytes([len(name)]) + name + b"".join(records) + b"\0"
	if version == 1:
		blocks = (len(result) + 511) // 512
		result.extend(b"\0" * (blocks * 512 - len(result)))
		struct.pack_into("<I", result, 0, blocks)
	else:
		struct.pack_into("<I", result, 0, len(result))
	return result
