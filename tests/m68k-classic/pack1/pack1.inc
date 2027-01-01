| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the pack1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are those of Inside Macintosh.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Pack1, 0xA9E8
	.set _GetResource, 0xA9A0
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 440

	.set G_RECORD, -64
	.set G_PB, -260
	.set PB_SIZE, 128

| The result record, big-endian, in the file PACK1.result.
	.set R_MAGIC, 0			| 'PAK1'
	.set R_FIRST, 4			| word: what the package answered to selector 7 (6 * 7 = 42)
	.set R_SECOND, 6		| word: and to selector 9 (54)
	.set R_STACK, 8			| long: the stack pointer after the two calls minus the one before them (0)
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x50414b31

	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
