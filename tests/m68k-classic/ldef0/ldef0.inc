| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the lnew2 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); _Pack0 is the List Manager package, whose routine is the selector word on top of the stack.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _DisposeWindow, 0xA914
	.set _Pack0, 0xA9E7
	.set _GetResource, 0xA9A0
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set LNEW, 0x0044
	.set LDISPOSE, 0x0028

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -64
	.set G_RECT, -72		| the window's Rect
	.set G_VIEW, -80		| the list's rView
	.set G_BOUNDS, -88		| the list's dataBounds
	.set G_PB, -260
	.set BELOW_A5, 440
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set G_CALLS, -96		| word: how many times the list definition ran
	.set G_DONE, -98		| word: how many times it got LDEF 0's answer back
	.set G_MASK, -100		| word: bit n set when it got message n
	.set G_NOLDEF, -102		| word: calls that found no LDEF 0 resource
	.set G_CELL, -110		| a Cell and a pad
| The result record, big-endian, in the file LDEF0.result.
	.set R_MAGIC, 0			| 'LD00'
	.set R_LIST, 4			| long: the ListHandle LNew gave (not NIL)
	.set R_CALLS, 8			| word: calls of the list definition
	.set R_DONE, 10			| word: calls whose LDEF 0 returned
	.set R_MASK, 12			| word: the messages seen (bit n: message n)
	.set R_NOLDEF, 14		| word: calls with no LDEF 0 resource
	.set R_LDEF0, 16		| long: the handle GetResource('LDEF', 0) gave
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x4C443030
	.set LADDROW, 0x0008
	.set LSETCELL, 0x0058
	.set LSETSELECT, 0x005C
	.set LDRAW, 0x0030

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
