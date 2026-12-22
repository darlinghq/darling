| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the lnew2 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); _Pack0 is the List Manager package, whose routine is the selector word on top of the stack.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _DisposeWindow, 0xA914
	.set _Pack0, 0xA9E7
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set LNEW, 0x0044
	.set LDISPOSE, 0x0028
	.set LADDROW, 0x0008
	.set LCLICK, 0x0018
	.set LLASTCLICK, 0x0040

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
	.set G_SEEN, -98		| word: the message of its first call
	.set G_LISTARG, -102		| long: the list it got
	.set G_RECT0, -110		| the cell rectangle it got at the first call
	.set G_CLOSED, -112		| word: 1 once it got lCloseMsg
| The result record, big-endian, in the file LNEW2.result.
	.set R_MAGIC, 0			| 'LST2'
	.set R_LIST, 4			| long: the ListHandle LNew gave (not NIL)
	.set R_INITMSG, 8		| word: the message of the first call of the definition (lInitMsg, 0)
	.set R_CALLS, 10		| word: the calls up to LNew's return (1: only lInitMsg)
	.set R_LISTARG, 12		| long: the list the definition got
	.set R_RECT, 16			| 8 bytes: the cell rectangle it got (cell 0,0: 10,10 to 26,110)
	.set R_CLOSED, 24		| word: 1 if the definition got lCloseMsg when the list was disposed of
	.set R_LASTCLICK, 28		| long: LLastClick after an LClick on the second row (v 1, h 0)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4C535432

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
