# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""Writes small programs that end in one way each, and files that are no programs, for check_end.c. Their names say what they do."""

import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from omf_write import literal, reloc, segment

out = Path(sys.argv[1])
out.mkdir(exist_ok=True)
MESSAGE = b"No \x07paper 100% \xc3n%s"


def program(name, code, *, relocations=(), data=b"", kind="B30000"):
	"""16-bit registers, then the code; relocations are (offset in the code, offset in the data, width, shift)."""
	start = bytes.fromhex("c2 30")
	code = start + bytes.fromhex(code)
	records = [literal(code + data)]
	records += [reloc(len(start) + at, len(code) + to, width, shift) for at, to, width, shift in relocations]
	(out / f"{name},{kind}").write_bytes(segment(1, "main", len(code) + len(data), records))


program("Quits", "22 a8 00 e1 29 20 00 00 00 00", relocations=[(6, 0, 4, 0)], data=b"\0\0")
program("Calls ROM", "a2 34 12 22 56 34 fe db")			# JSL $FE3456
program("Starts BASIC", "5c 00 e0 00")						# JML $00E000
program("Calls the Monitor", "38 fb 22 69 ff 00")			# XCE to emulation mode, JSL $00FF69
program("Boots a disk", "5c 00 c6 00")						# JML $00C600
program("Boots slot 5", "5c 00 c5 00")						# JML $00C500
program("Clears the screen", "22 58 fc 00 db")			# JSL $00FC58 in native mode
program("Control Panel", "22 90 00 e1 db")				# JSL $E10090
program("Unknown ROM place", "22 01 f8 ff db")			# JSL $FFF801
program("Uses SmartPort", "5c 0d c5 00")					# JML $00C50D
program("Own toolset", "a2 34 09 22 00 00 e1 db")			# a tool call with an unknown stack frame
# LDA $00C0E9, then LDA $00C0EC, CMP #$D5, BNE back: the first byte of every mark
program("Reads the disk", "e2 20 af e9 c0 00 af ec c0 00 c9 d5 d0 f8 db")
# The same for $6000 bytes at most, with DEX, BNE; then LDA $00C0E8 and Quit
program("Tries the disk", "a2 00 60 e2 20 af e9 c0 00 af ec c0 00 c9 d5 f0 04 ca d0 f5 ea af e8 c0 00 c2 30 22 a8 00 e1 29 20 00 00 00 00",
	relocations=[(33, 0, 4, 0)], data=b"\0\0")
program("Looks at the disk", "e2 20 af e9 c0 00 af ec c0 00 af ee c0 00 c2 30 22 a8 00 e1 29 20 00 00 00 00",
	relocations=[(22, 0, 4, 0)], data=b"\0\0")
program("Breaks", "00 00")
program("Stops the processor", "db")
# Two calls of the operating system with a number that is not known, then a software break
program("Breaks later", "22 a8 00 e1 77 20 00 00 00 00 22 a8 00 e1 77 20 00 00 00 00 00 00")
program("Gives up", "f4 34 12 f4 00 00 f4 00 00 a2 03 15 22 00 00 e1 db",
	relocations=[(4, 0, 2, -16), (7, 0, 2, 0)], data=bytes([len(MESSAGE)]) + MESSAGE)
program("Gives up silently", "f4 01 02 f4 00 00 f4 00 00 a2 03 15 22 00 00 e1 db")
# The language card gets a STP at $D000: two reads of $C08B let the program write there.
program("Runs in the language card", "e2 20 af 8b c0 00 af 8b c0 00 a9 db 8f 00 d0 00 5c 00 d0 00")
(out / "Older system,FF2000").write_bytes(b"\x4c\x00\x20" + b"\0" * 100)


def volume(entries, name=b"DISK"):
	disk = bytearray(819200)
	block = 2 * 512
	disk[block + 4] = 0xF0 | len(name)
	disk[block + 5:block + 5 + len(name)] = name
	disk[block + 35:block + 37] = bytes((39, 13))
	for i, (entry, kind) in enumerate(entries, 1):
		at = block + 4 + 39 * i
		disk[at] = 0x10 | len(entry)
		disk[at + 1:at + 1 + len(entry)] = entry
		disk[at + 16] = kind
	return disk


def image(disk, size=None):
	header = bytearray(64)
	header[0:4] = b"2IMG"
	header[8] = 64
	header[12] = 1
	header[24:28] = (64).to_bytes(4, "little")
	header[28:32] = (len(disk) if size is None else size).to_bytes(4, "little")
	return bytes(header + disk)


(out / "Own system.2mg").write_bytes(image(bytearray(b"\x01\x20\x00" + b"\0" * 819197)))
(out / "Old programs.po").write_bytes(volume([(b"START.SYSTEM", 0xFF), (b"TEXT", 4)]))
(out / "New programs.2mg").write_bytes(image(volume([(b"START.SYSTEM", 0xFF), (b"PAINT", 0xB3)])))
(out / "Documents.po").write_bytes(volume([(b"LETTER", 4)]))
(out / "Cut off.2mg").write_bytes(image(bytearray(1024), 819200))
