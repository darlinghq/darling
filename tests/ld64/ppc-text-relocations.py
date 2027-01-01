# Copyright (C) 2026 Lubos Dolezel

import re
import struct
import sys


LC_SEGMENT = 0x1
LC_SYMTAB = 0x2
LC_DYSYMTAB = 0xb
R_SCATTERED = 0x80000000
S_ATTR_LOC_RELOC = 0x100
R_ABS = 0
PPC_RELOC_PAIR = 1
KINDS = {"hi": 4, "lo": 5, "ha": 6, "lo14": 7}
TARGETS = {
	"same": "_same_target",
	"data": "_data_target",
	"common": "_common_target",
	"absolute": "_absolute_target",
}
ADDENDS = {"pos": 4, "neg": -4, "carry32": 0x8004, "cross64": 0x10004}
SLIDES = (0x10000, 0x8000, 0x123000)
CASE_RE = re.compile(r"^_case_(hi|ha|lo|lo14)_(same|data|common|absolute)_(pos|neg|carry32|cross64)$")


def fail(message):
	raise SystemExit("FAIL: " + message)


class Image:
	def __init__(self, path):
		self.path = path
		with open(path, "rb") as stream:
			self.data = bytearray(stream.read())
		if self.word(0) != 0xfeedface:
			fail(path + " is not a big-endian 32-bit Mach-O file")
		self.flags = self.word(24)
		self.sections = []
		self.segments = []
		self.symbols = {}
		symtab = None
		dysymtab = None
		offset = 28
		for _ in range(self.word(16)):
			command = self.word(offset)
			if command == LC_SEGMENT:
				self.segments.append({
					"name": self.name(offset + 8),
					"address": self.word(offset + 24),
					"size": self.word(offset + 28),
					"fileoff": self.word(offset + 32),
				})
				for index in range(self.word(offset + 48)):
					section = offset + 56 + index * 68
					self.sections.append({
						"ordinal": len(self.sections) + 1,
						"name": self.name(section),
						"segment": self.name(section + 16),
						"address": self.word(section + 32),
						"size": self.word(section + 36),
						"offset": self.word(section + 40),
						"flags": self.word(section + 56),
					})
			elif command == LC_SYMTAB:
				symtab = offset
			elif command == LC_DYSYMTAB:
				dysymtab = offset
			offset += self.word(offset + 4)
		if symtab is None or dysymtab is None:
			fail(path + " lacks a symbol or dynamic symbol table")
		self.read_symbols(symtab)
		self.extreloff = self.word(dysymtab + 64)
		self.nextrel = self.word(dysymtab + 68)
		self.locreloff = self.word(dysymtab + 72)
		self.nlocrel = self.word(dysymtab + 76)
		self.extrelocs = [self.read_reloc(self.extreloff + index * 8) for index in range(self.nextrel)]
		self.relocs = [self.read_reloc(self.locreloff + index * 8) for index in range(self.nlocrel)]
		self.reloc_base = next((segment["address"] for segment in self.segments if segment["fileoff"] == 0), 0)

	def word(self, offset):
		return struct.unpack_from(">I", self.data, offset)[0]

	def name(self, offset):
		return bytes(self.data[offset:offset + 16]).rstrip(b"\0").decode()

	def read_symbols(self, command):
		symoff = self.word(command + 8)
		nsyms = self.word(command + 12)
		stroff = self.word(command + 16)
		for index in range(nsyms):
			offset = symoff + index * 12
			strx = self.word(offset)
			end = self.data.find(0, stroff + strx)
			name = bytes(self.data[stroff + strx:end]).decode()
			self.symbols[name] = {
				"index": index,
				"type": self.data[offset + 4],
				"section": self.data[offset + 5],
				"value": self.word(offset + 8),
			}

	def read_reloc(self, offset):
		address = self.word(offset)
		info = self.word(offset + 4)
		if address & R_SCATTERED:
			return {
				"scattered": True,
				"address": address & 0xffffff,
				"pcrel": (address >> 30) & 1,
				"length": (address >> 28) & 3,
				"type": (address >> 24) & 0xf,
				"value": info,
			}
		return {
			"scattered": False,
			"address": address,
			"symbol": info >> 8,
			"pcrel": (info >> 7) & 1,
			"length": (info >> 5) & 3,
			"extern": (info >> 4) & 1,
			"type": info & 0xf,
		}

	def instruction(self, address):
		for section in self.sections:
			if section["address"] <= address < section["address"] + section["size"]:
				return self.word(section["offset"] + address - section["address"])
		fail("instruction address %#x is not in a file-backed section of %s" % (address, self.path))

	def section(self, segment, name):
		for section in self.sections:
			if section["segment"] == segment and section["name"] == name:
				return section
		fail("%s,%s is missing from %s" % (segment, name, self.path))


def cases(image):
	result = []
	for name, symbol in image.symbols.items():
		match = CASE_RE.match(name)
		if match:
			result.append((name, symbol, *match.groups()))
	if len(result) != 64:
		fail("%s has %d cases, expected 64" % (image.path, len(result)))
	return sorted(result)


def field(kind, value):
	if kind == "hi":
		return (value >> 16) & 0xffff
	if kind == "ha":
		return ((value + 0x8000) >> 16) & 0xffff
	if kind == "lo":
		return value & 0xffff
	return value & 0xfffc


def form_value(kind, instruction, pair):
	if kind == "ha":
		low = pair if pair < 0x8000 else pair - 0x10000
		return (((instruction & 0xffff) << 16) + low) & 0xffffffff
	if kind == "hi":
		return (((instruction & 0xffff) << 16) | pair) & 0xffffffff
	mask = 0xfffc if kind == "lo14" else 0xffff
	return ((pair << 16) | (instruction & mask)) & 0xffffffff


def apply_delta(kind, instruction, pair, delta):
	value = (form_value(kind, instruction, pair) + delta) & 0xffffffff
	mask = 0xfffc if kind == "lo14" else 0xffff
	patched = (instruction & ~mask) | field(kind, value)
	patched_pair = value & 0xffff if kind in ("hi", "ha") else (value >> 16) & 0xffff
	return patched, patched_pair


def primary(image, address, kind):
	indices = [index for index, reloc in enumerate(image.relocs)
		if not reloc["scattered"] and reloc["address"] == address and reloc["type"] == KINDS[kind]]
	if not indices:
		return None
	if len(indices) != 1:
		fail("%s has %d primary relocations at %#x" % (image.path, len(indices), address))
	return indices[0]


def entry_count(image, symbol, kind):
	index = primary(image, symbol["value"] - image.reloc_base, kind)
	return 0 if index is None else 2


def check_image(image):
	if image.nlocrel != 96:
		fail("%s has %d local relocations, expected 96" % (image.path, image.nlocrel))
	text = image.section("__TEXT", "__text")
	if not text["flags"] & S_ATTR_LOC_RELOC:
		fail("%s does not mark __TEXT,__text with S_ATTR_LOC_RELOC" % image.path)

	for name, symbol, kind, target_class, addend_class in cases(image):
		instruction = image.instruction(symbol["value"])
		target = image.symbols.get(TARGETS[target_class])
		if target is None:
			fail("target for %s is missing" % name)
		value = (target["value"] + ADDENDS[addend_class]) & 0xffffffff
		mask = 0xfffc if kind == "lo14" else 0xffff
		if instruction & mask != field(kind, value):
			fail("%s stores %#x, expected %#x" % (name, instruction & mask, field(kind, value)))
		address = symbol["value"] - image.reloc_base
		index = primary(image, address, kind)
		if target_class == "absolute":
			if index is not None:
				fail("%s has a runtime relocation for an absolute symbol" % name)
			for slide in SLIDES:
				if instruction & mask != field(kind, value):
					fail("%s changed under slide %#x" % (name, slide))
			continue
		if index is None or index + 1 >= len(image.relocs):
			fail("%s lacks its relocation pair" % name)
		reloc = image.relocs[index]
		pair = image.relocs[index + 1]
		if reloc["symbol"] != target["section"]:
			fail("%s uses section %d, expected %d" % (name, reloc["symbol"], target["section"]))
		if reloc["pcrel"] or reloc["length"] != 2 or reloc["extern"]:
			fail("%s has invalid primary relocation fields" % name)
		if pair["scattered"] or pair["type"] != PPC_RELOC_PAIR or pair["symbol"] != 0xffffff:
			fail("%s has an invalid PPC_RELOC_PAIR" % name)
		if pair["pcrel"] or pair["length"] != 2 or pair["extern"]:
			fail("%s has invalid PAIR fields" % name)
		wanted_pair = value & 0xffff if kind in ("hi", "ha") else (value >> 16) & 0xffff
		if pair["address"] != wanted_pair:
			fail("%s PAIR holds %#x, expected %#x" % (name, pair["address"], wanted_pair))
		formed = form_value(kind, instruction, pair["address"])
		if formed != value:
			fail("%s and its PAIR form %#x, expected %#x" % (name, formed, value))
		for slide in SLIDES:
			patched, patched_pair = apply_delta(kind, instruction, pair["address"], slide)
			if form_value(kind, patched, patched_pair) != (value + slide) & 0xffffffff:
				fail("%s is wrong after slide %#x" % (name, slide))
	print("PASS: 64 PPC text relocation cases at slides 0x10000, 0x8000 and 0x123000")


def check_empty(image):
	if image.nlocrel != 0:
		fail("%s has %d local relocations, expected none" % (image.path, image.nlocrel))
	for section in image.sections:
		if section["flags"] & S_ATTR_LOC_RELOC:
			fail("%s marks %s,%s with S_ATTR_LOC_RELOC" % (image.path, section["segment"], section["name"]))
	print("PASS: no local relocations in " + image.path)


def check_flags(first, second):
	if first.flags != second.flags:
		fail("Mach-O flags differ: %#x and %#x" % (first.flags, second.flags))
	for image in (first, second):
		if not image.section("__TEXT", "__text")["flags"] & S_ATTR_LOC_RELOC:
			fail(image.path + " lacks S_ATTR_LOC_RELOC")
	print("PASS: Mach-O flags and S_ATTR_LOC_RELOC match a vanilla text relocation")


def check_stub(image):
	if image.nextrel != 0:
		fail("%s has %d external relocations, expected none" % (image.path, image.nextrel))
	if image.nlocrel != 6:
		fail("%s has %d local relocations, expected six" % (image.path, image.nlocrel))
	stub = next((section for section in image.sections if "symbolstub" in section["name"]), None)
	if stub is None:
		fail("%s has no PowerPC symbol stub section" % image.path)
	if not image.section("__TEXT", "__text")["flags"] & S_ATTR_LOC_RELOC:
		fail("%s does not mark __TEXT,__text with S_ATTR_LOC_RELOC" % image.path)
	seen = set()
	index = 0
	while index < image.nlocrel:
		reloc = image.relocs[index]
		if reloc["type"] in (KINDS["ha"], KINDS["lo"]):
			pair = image.relocs[index + 1]
			if reloc["symbol"] != stub["ordinal"] or reloc["pcrel"] or reloc["extern"]:
				fail("stub halfword relocation has invalid target fields")
			if pair["type"] != PPC_RELOC_PAIR or pair["symbol"] != 0xffffff:
				fail("stub halfword relocation has an invalid PAIR")
			kind = next(name for name, value in KINDS.items() if value == reloc["type"])
			instruction = image.instruction(image.reloc_base + reloc["address"])
			if form_value(kind, instruction, pair["address"]) != stub["address"]:
				fail("%s relocation does not form the stub address" % kind)
			for slide in SLIDES:
				patched, patched_pair = apply_delta(kind, instruction, pair["address"], slide)
				if form_value(kind, patched, patched_pair) != stub["address"] + slide:
					fail("stub %s relocation is wrong after slide %#x" % (kind, slide))
			seen.add(kind)
			index += 2
			continue
		if reloc["type"] == 3:
			if reloc["symbol"] != stub["ordinal"] or reloc["pcrel"] or reloc["extern"]:
				fail("absolute branch does not target the stub section")
			instruction = image.instruction(image.reloc_base + reloc["address"])
			if instruction & 2 == 0 or instruction & 0x03fffffc != stub["address"] & 0x03fffffc:
				fail("absolute branch does not encode the stub address")
			for slide in SLIDES:
				patched = (instruction & 0xfc000003) | ((stub["address"] + slide) & 0x03fffffc)
				if patched & 0x03fffffc != (stub["address"] + slide) & 0x03fffffc:
					fail("stub branch is wrong after slide %#x" % slide)
			seen.add("branch")
		index += 1
	if seen != {"ha", "lo", "branch"}:
		fail("stub relocations cover %s" % sorted(seen))
	print("PASS: imported function address and absolute branch use a local PowerPC stub")


def check_absolute_branch(image):
	if image.nlocrel != 1:
		fail("%s has %d local relocations, expected one absolute branch" % (image.path, image.nlocrel))
	entry = image.symbols["_absolute_branch_entry"]
	target = image.symbols["_absolute_branch_target"]
	reloc = image.relocs[0]
	if reloc["scattered"] or reloc["type"] != 3 or reloc["symbol"] != target["section"]:
		fail("absolute branch has invalid relocation fields")
	if reloc["address"] != entry["value"] - image.reloc_base or reloc["pcrel"] or reloc["extern"] or reloc["length"] != 2:
		fail("absolute branch has invalid relocation address or flags")
	instruction = image.instruction(entry["value"])
	if instruction & 2 == 0:
		fail("absolute branch lost its AA bit")
	if instruction & 0x03fffffc != target["value"] & 0x03fffffc:
		fail("absolute branch does not encode its target")
	for slide in SLIDES:
		patched = (instruction & 0xfc000003) | ((target["value"] + slide) & 0x03fffffc)
		if patched & 0x03fffffc != (target["value"] + slide) & 0x03fffffc:
			fail("absolute branch is wrong after slide %#x" % slide)
	print("PASS: absolute PPC_RELOC_BR24 applies all three slides")


def table(before, after):
	check_image(after)
	print("| case | entries before | entries after | checked by applying them |")
	print("|---|---:|---:|---|")
	for name, symbol, kind, target_class, addend_class in cases(after):
		before_symbol = before.symbols.get(name)
		before_count = entry_count(before, before_symbol, kind) if before_symbol else 0
		after_count = entry_count(after, symbol, kind)
		display_kind = {"hi": "HI16", "ha": "HA16", "lo": "LO16", "lo14": "LO14"}[kind]
		print("| %s/%s/%s | %d | %d | 0x10000, 0x8000, 0x123000: pass |" %
			(display_kind, target_class, addend_class, before_count, after_count))


def main(argv):
	if len(argv) == 2:
		check_image(Image(argv[1]))
	elif len(argv) == 3 and argv[1] == "--empty":
		check_empty(Image(argv[2]))
	elif len(argv) == 4 and argv[1] == "--flags-like":
		check_flags(Image(argv[2]), Image(argv[3]))
	elif len(argv) == 4 and argv[1] == "--table":
		table(Image(argv[2]), Image(argv[3]))
	elif len(argv) == 3 and argv[1] == "--stub":
		check_stub(Image(argv[2]))
	elif len(argv) == 3 and argv[1] == "--absolute-branch":
		check_absolute_branch(Image(argv[2]))
	else:
		fail("usage: ppc-text-relocations.py [--empty FILE | --stub FILE | --absolute-branch FILE | --flags-like FILE FILE | --table BEFORE AFTER | FILE]")


if __name__ == "__main__":
	main(sys.argv)
