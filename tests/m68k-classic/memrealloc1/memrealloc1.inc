| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the ReallocateHandle and EmptyHandle fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewHandle, 0xA122
	.set _GetHandleSize, 0xA025
	.set _ReallocateHandle, 0xA027
	.set _EmptyHandle, 0xA02B
	.set _HLock, 0xA029
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -64
	.set G_PB, -192
	.set BELOW_A5, 400
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file MREALLOC1.result.
	.set R_MAGIC, 0			| 'MRH1'
	.set R_E_EMPTY, 4		| word: the result of EmptyHandle on a handle with a block
	.set R_MASTER_EMPTY, 6		| long: the handle's master pointer after it
	.set R_E_REALLOC, 10		| word: the result of ReallocateHandle(32) on the empty handle
	.set R_SIZE, 12			| word: GetHandleSize after it
	.set R_HAS_BLOCK, 14		| word: 1 if the master pointer is not NIL
	.set R_DATA, 16			| 8 bytes: the first and the last 4 bytes of the 32 bytes, written and read back
	.set R_E_FULL, 24		| word: the result of ReallocateHandle(0x70000000) on an empty handle
	.set R_MASTER_FULL, 26		| long: the master pointer after that, which must still be NIL
	.set R_E_LOCKED, 30		| word: the result of EmptyHandle on a locked handle
	.set R_LOCKED_HAS, 32		| word: 1 if the locked handle still has its block
	.set R_E_NIL, 34		| word: the result of EmptyHandle on a NIL handle
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x4D524831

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
