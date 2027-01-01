| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the cdef0 fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _DisposeWindow, 0xA914
	.set _GetResource, 0xA9A0
	.set _NewControl, 0xA954
	.set _Draw1Control, 0xA96D
	.set _TestControl, 0xA966
	.set _DisposeControl, 0xA955
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -64
	.set G_RECT, -72		| the window's Rect
	.set G_BOUNDS, -88		| the button's rectangle
	.set G_PB, -260
	.set BELOW_A5, 440
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set G_CALLS, -96		| word: how many times the definition ran
	.set G_DONE, -98		| word: how many times it got CDEF 0's answer back
	.set G_MASK, -100		| word: bit n set when it got message n (0 to 15)
	.set G_NOCDEF, -102		| word: calls that found no CDEF 0 resource
| The result record, big-endian, in the file CDEF0.result.
	.set R_MAGIC, 0			| 'CD00'
	.set R_CONTROL, 4		| long: the ControlHandle NewControl gave (not NIL)
	.set R_CALLS, 8			| word: calls of the definition
	.set R_DONE, 10			| word: calls whose CDEF 0 returned
	.set R_MASK, 12			| word: the messages seen
	.set R_NOCDEF, 14		| word: calls with no CDEF 0 resource
	.set R_INSIDE, 16		| word: TestControl of a point inside (10, the button part)
	.set R_OUTSIDE, 18		| word: TestControl of a point outside (0)
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x43443030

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
