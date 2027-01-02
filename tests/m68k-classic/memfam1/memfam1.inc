| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the memfam1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _MaxBlock, 0xA061
	.set _PurgeSpace, 0xA062
	.set _StackSpace, 0xA065
	.set _NewPtr, 0xA11E
	.set _SetPtrSize, 0xA020
	.set _GetPtrSize, 0xA021
	.set _NewEmptyHandle, 0xA166
	.set _HandleZone, 0xA126
	.set _PtrZone, 0xA148
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file MEMFAM1.result: what the Memory Manager calls answered.
	.set R_MAGIC, 0			| MMF1
	.set R_MAXBLOCK, 4		| long: MaxBlock
	.set R_TOTAL, 8			| long: PurgeSpace total (D0)
	.set R_CONTIG, 12		| long: PurgeSpace contiguous (A0)
	.set R_STACK, 16		| long: StackSpace
	.set R_EMPTY, 20		| long: the block address of the handle NewEmptyHandle gave (0)
	.set R_SIZE, 24			| long: GetPtrSize after SetPtrSize to 64
	.set R_ZONES, 28		| word: 1 if HandleZone and PtrZone both answered ApplicationZone
	.set R_ERR, 30			| word: MemError after SetPtrSize
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4D4D4631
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
