| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the cdefpk1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _DisposeWindow, 0xA914
	.set _NewControl, 0xA954
	.set _DisposeControl, 0xA955
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Read, 0xA002
	.set _Close, 0xA001
	.set _ReallocateHandle, 0xA027
	.set _GetOSTrapAddress, 0xA346
	.set _SetOSTrapAddress, 0xA247

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 440

	.set G_RECORD, -64
	.set G_RECT, -72
	.set G_OLD, -76			| long: the routine that was in the $A0FC vector
	.set G_CALLS, -78		| word: how many times the control definition ran
	.set G_FIRST, -80		| word: the message of its first call
	.set G_PB, -260

	.set PB_SIZE, 128
	.set FRAME, -(PB_SIZE + 8)
| The result record, big-endian, in the file CDEFPK1.result.
	.set R_MAGIC, 0			| 'CDP1'
	.set R_CONTROL, 4		| long: the ControlHandle NewControl gave (not NIL)
	.set R_CALLS, 8			| word: how many times the control definition ran (at least 1)
	.set R_FIRST, 10		| word: its first message (initCntl, 3)
	.set R_HOOKS, 12		| word: how many times the routine in the vector unpacked the CDEF
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x43445031
	.set CDEF_ID, 120

	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
