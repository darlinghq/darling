# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

"""Writes small programs that end in one way each, for check_launcher.py."""

import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from omf_write import le, literal, reloc, segment

START = "c2 30 4b ab"                                         # 16-bit registers; the data bank is that of the program
QUIT = ["22 a8 00 e1 29 20", ("long", "quit"), "00 00"]       # Quit of GS/OS, and a software break if it comes back
UNKNOWN_CALL = "22 a8 00 e1 77 20 00 00 00 00"                # a call of GS/OS with a number that is not known
MESSAGE = b"This program needs another system. Press a key to quit."
BRANCHES = {"back": b"\xf0", "differs": b"\xd0", "less": b"\x90"}


def word(value):
	return b"\xf4" + le(value, 2)


def tool(number):
	return b"\xa2" + le(number, 2) + bytes.fromhex("22 00 00 e1")


def program(out, name, code, data=(), pointers=()):
	"""The parts of the code are hexadecimal text, bytes, and (kind, label): push = the address on the stack, long = the address, near = its
	low word, here = the label itself, back = BEQ to it, differs = BNE to it, less = BCC to it. The data are (label, bytes), and the pointers
	in them (label, offset, label that it points to)."""
	image, relocations, labels, wanted = bytearray(), [], {}, []
	for part in [START, *code]:
		if isinstance(part, str):
			image += bytes.fromhex(part)
		elif isinstance(part, bytes):
			image += part
		elif part[0] == "here":
			labels[part[1]] = len(image)
		elif part[0] in BRANCHES:
			image += BRANCHES[part[0]] + bytes([labels[part[1]] - len(image) - 2 & 255])
		elif part[0] == "push":
			wanted += [(len(image) + 1, part[1], 2, -16), (len(image) + 4, part[1], 2, 0)]
			image += b"\xf4\0\0\xf4\0\0"
		else:
			width = 2 if part[0] == "near" else 4
			wanted.append((len(image), part[1], width, 0))
			image += bytes(width)
	for label, value in [("quit", bytes(2)), *data]:
		labels[label] = len(image)
		image += value
	wanted += [(labels[label] + at, to, 4, 0) for label, at, to in pointers]
	records = [literal(bytes(image))] + [reloc(at, labels[label], width, shift) for at, label, width, shift in wanted]
	(out / f"{name},B30000").write_bytes(segment(1, "main", len(image), records))


# The Memory Manager, a direct page of $400 bytes, QuickDraw II in 640 mode and the Event Manager. The program's direct page has the handle at 0,
# the address of the new page at 4 and the user ID at 8.
MANAGERS = [word(0), tool(0x0202), "68 85 08",
	word(0), word(0), word(0), word(0x400), "a5 08 48", word(0xc005), word(0), word(0), tool(0x0902), "68 85 00 68 85 02 a7 00 85 04",
	"a5 04 48", word(0x80), word(0), "a5 08 48", tool(0x0204),
	"a5 04 18 69 00 03 48", word(20), word(0), word(640), word(0), word(200), "a5 08 48", tool(0x0206)]
SAY = [word(0xffff), tool(0x1504), word(60), word(90), tool(0x3a04), ("push", "message"), tool(0xa504)]
POST_KEY = [word(0), word(3), word(0), word(0x20), tool(0x1406), "68"]
WAIT = [("here", "wait"), word(0), word(0x000a), ("push", "event"), tool(0x0a06), "68", ("back", "wait")]
WORDS = [("message", bytes([len(MESSAGE)]) + MESSAGE), ("event", bytes(16))]
# LDX #$6000, 8-bit registers; LDA $00C0E9 for the drive; LDA $00C0EC, CMP #$D5, BEQ out, DEX, BNE; LDA $00C0E8, 16-bit registers
TRY_DISK = "a2 00 60 e2 20 af e9 c0 00 af ec c0 00 c9 d5 f0 03 ca d0 f5 af e8 c0 00 c2 30"
# The same search again and again for 40 seconds (2,400 ticks), and after each time a look for an event
TICKS = [word(0), word(0), tool(0x1006), "68 fa"] # TickCount, its low word in A
SEARCH = [*TICKS, "85 0c", ("here", "again"), TRY_DISK, word(0), word(0x000a), ("push", "event"), tool(0x0a06), "68", *TICKS,
	"38 e5 0c c9 60 09", ("less", "again")]
# 300 times: another color, so that the screen is drawn again, and then a wait until the count of the ticks is one more than it was. A count that
# has gone past that number would not come back to it before the time of the test is over.
EACH_TICK = ["a9 2c 01 85 0c", ("here", "next"), word(0), word(0), "a5 0c 48", tool(0x1004), *TICKS, "1a 85 0e",
	("here", "same"), *TICKS, "c5 0e", ("differs", "same"), "c6 0c", ("differs", "next")]

# Line 100 asks for an interrupt; the program goes on until the routine has run 60 times. The routine adds one to the byte behind it: PHB, PHK, PLB,
# PER, LDY #0, LDA (1,S),Y, INC, STA (1,S),Y, PLX twice, PLB, CLC, RTL
LINES = [word(0x0a), ("push", "line"), tool(0x1003), word(100), word(0xc0), tool(0x1204), word(0x0c), tool(0x2303),
	("push", "times"), "68 85 10 68 85 12", ("here", "more"), "a7 10 29 ff 00 c9 3c 00", ("less", "more"), word(0x0d), tool(0x2303)]
ROUTINE = [("line", bytes.fromhex("8b 4b ab 62 0c 00 a0 00 b3 01 1a 93 01 fa fa ab 18 6b")), ("times", bytes(2))]

# A block of one byte with its handle at $14, and the address of its data at $18 once something is in it
NEW_BLOCK = [word(0), word(0), word(0), word(1), "a5 08 48", word(0), word(0), word(0), tool(0x0902), "68 85 14 68 85 16"]
BLOCK = "d4 16 d4 14"
LOCK_BLOCK = [BLOCK, tool(0x2002), "a7 14 85 18 a0 02 00 b7 14 85 1a"]
TO_CLIPBOARD = tool(0x0c16) # PutScrap adds to what is there.
# The message of the files that were opened with the program: the word behind its header of 6 bytes is 0 to open them and 1 to print them, and
# the name of the first file follows. The digit of that word goes to the clipboard, and behind it what ProDOS 16 reads from the file. There is a
# software break if a call fails.
FAILS = "90 02 00 00"
DOCUMENT = [*NEW_BLOCK, word(2), word(1), BLOCK, tool(0x1501), FAILS, *LOCK_BLOCK,
	"a0 06 00 b7 18 18 69 30 00 8d", ("near", "digit"), "a5 18 18 69 08 00 8d", ("near", "name"), "a5 1a 69 00 00 8d", ("near", "name high"),
	"22 a8 00 e1 10 00", ("long", "file"), FAILS, "ad", ("near", "file"), "8d", ("near", "part"), "22 a8 00 e1 12 00", ("long", "part"), FAILS,
	tool(0x0216), tool(0x0b16), word(0), word(1), word(0), ("push", "digit"), TO_CLIPBOARD, FAILS,
	word(0), "ad", ("near", "got"), "48", word(0), ("push", "text"), TO_CLIPBOARD, FAILS]
DOCUMENT_DATA = [("digit", bytes(2)), ("file", bytes(2)), ("name", bytes(2)), ("name high", bytes(6)),
	("part", bytes(6)), ("request", b"\x40\0\0\0"), ("got", bytes(4)), ("text", bytes(64))]
# The text of the clipboard goes back to it with a word before it.
PASTED = b"pasted: "
PASTE = [*NEW_BLOCK, tool(0x0216), BLOCK, word(0), tool(0x0d16), FAILS, *LOCK_BLOCK, tool(0x0b16),
	word(0), word(len(PASTED)), word(0), ("push", "pasted"), TO_CLIPBOARD, FAILS,
	word(0), word(0), BLOCK, tool(0x1802), word(0), "d4 1a d4 18", TO_CLIPBOARD, FAILS] # The size stays on the stack as the first argument.


def write(out):
	out.mkdir(exist_ok=True)
	program(out, "Quits", QUIT)
	program(out, "Works and quits", [*MANAGERS, *SAY, *POST_KEY, *WAIT, *QUIT], WORDS)
	program(out, "Is refused and quits", [UNKNOWN_CALL, *QUIT])
	program(out, "Is refused and says so", [UNKNOWN_CALL, *MANAGERS, *SAY, *POST_KEY, *WAIT, *QUIT], WORDS)
	program(out, "Is refused and waits", [UNKNOWN_CALL, *MANAGERS, *SAY, *WAIT, *QUIT], WORDS)
	program(out, "Tries the disk", [TRY_DISK, *QUIT])
	program(out, "Tries the disk and works", [TRY_DISK, *MANAGERS, *SAY, *POST_KEY, *WAIT, *QUIT], WORDS)
	program(out, "Tries the disk and waits", [TRY_DISK, *MANAGERS, *SAY, *WAIT, *QUIT], WORDS)
	program(out, "Reads the disk and looks for events", [*MANAGERS, *SAY, *SEARCH, *QUIT], WORDS)
	program(out, "Reads the disk", ["e2 20 af e9 c0 00 af ec c0 00 c9 d5 d0 f8 db"])
	program(out, "Waits for each tick", [*MANAGERS, *EACH_TICK, *QUIT])
	program(out, "Waits for a line of the screen", [*MANAGERS, *LINES, *QUIT], ROUTINE)
	# MessageCenter deletes the message with the files that were opened with the program. There is a software break if there is none.
	program(out, "Wants a document", [word(3), word(1), word(0), word(0), tool(0x1501), "90 02 00 00", *QUIT])
	program(out, "Copies its document", [*MANAGERS, *DOCUMENT, *QUIT], DOCUMENT_DATA, [("part", 2, "text")])
	program(out, "Copies what it pastes", [*MANAGERS, *PASTE, *QUIT], [("pasted", PASTED)])
	# TLTextMountVolume, whose dialog stays until it is answered. The texts are of odd and even lengths.
	program(out, "Asks for a disk", [*MANAGERS, word(0), ("push", "line1"), ("push", "line2"), ("push", "yes"), ("push", "no"), tool(0x1201),
		"68", *QUIT], [("line1", b"\x0cInsert disk:"), ("line2", b"\x05Data2"), ("yes", b"\x02OK"), ("no", b"\x06Cancel")])
	# GetFileInfo of GS/OS for the boot file on the system disk, which "*" stands for. A software break if it is not there.
	program(out, "Looks for the boot file", ["22 a8 00 e1 06 20", ("long", "info"), "90 02 00 00", *QUIT],
		[("path", b"\x08\0*/PRODOS"), ("info", b"\2\0\0\0\0\0\0\0")], [("info", 2, "path")])
	program(out, "Breaks", ["00 00"])
	# Quit with the path of a program that is to be started next
	program(out, "Starts another", ["22 a8 00 e1 29 20", ("long", "next"), "00 00"], [("path", b"\6\0Breaks"), ("next", b"\1\0\0\0\0\0")],
		[("next", 2, "path")])


if __name__ == "__main__":
	write(Path(sys.argv[1]))
