| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the menusize1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are those of Inside Macintosh.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetResource, 0xA9A0
	.set _HandToHand, 0xA9E1
	.set _HPurge, 0xA049
	.set _GetMenu, 0xA9BF
	.set _CalcMenuSize, 0xA948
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

| The result record, big-endian, in the file MENUSIZE1.result.
	.set R_MAGIC, 0			| 'MSZ1'
	.set R_COPY, 4			| long: menuWidth and menuHeight of a copy of 'MENU' 128 after CalcMenuSize
	.set R_MENU, 8			| long: the same of the menu GetMenu makes of it
	.set R_RESULT, 12		| word: HandToHand's result
	.set R_PURGEABLE, 16		| long: the same of the copy, made purgeable, sized again
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x4d535a31

	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
