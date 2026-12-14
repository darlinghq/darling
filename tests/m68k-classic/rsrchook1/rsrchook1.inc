| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the rsrchook1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Read, 0xA002
	.set _Close, 0xA001
	.set _GetResource, 0xA9A0
	.set _LoadResource, 0xA9A2
	.set _SetResLoad, 0xA99B
	.set _ReallocateHandle, 0xA027
	.set _GetOSTrapAddress, 0xA346
	.set _SetOSTrapAddress, 0xA247

| The jump table: A5 offset of the table (CODE 0 header), two 8-byte entries (main in segment 1, the routine in segment 2).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 16
| The A5 world.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_CALLS, -184		| long: how many times the hook ran
	.set G_OLD, -188		| long: the routine that was in the $A0FC vector before the hook
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file RSRCHOOK1.result.
	.set R_MAGIC, 0			| 'RHK2'
	.set R_CALLS, 4			| long: the number of calls of the hook in all
	.set R_B128, 8			| byte: the first byte of 'TEST' 128 (0x5A: the hook called the default routine, which loads it, and changed it in place)
	.set R_B130, 9			| byte: the first byte of 'TEST' 130 (0x43: the hook chained to the default routine, which loads it)
	.set R_ATTR, 10			| byte: the attribute byte of the reference of 'TEST' 129, as the hook saw it at offset 4
	.set R_NOLOAD_EMPTY, 11		| byte: 1 if the handle of 'TEST' 131 got with ResLoad off had no block
	.set R_RAW, 12			| 4 bytes: what the hook read from 'TEST' 129 through the reference number of the map
	.set R_UNPACKED, 16		| 4 bytes: 'TEST' 129 as the program got it (the hook gave the empty handle a block and wrote it)
	.set R_DATAOFF, 20		| long: the first long of the map the hook saw (the offset of the resource data in the file)
	.set R_ID, 24			| word: the ID in the reference of 'TEST' 129, as the hook saw it
	.set R_NOLOAD_CALLS, 26		| word: how many times the hook ran for the look-up with ResLoad off (0)
	.set R_LOAD_CALLS, 28		| word: how many times it ran for LoadResource of that empty handle (1)
	.set R_LOAD_B, 30		| byte: the first byte of 'TEST' 131 after LoadResource (0x44)
	.set R_SEG, 32			| long: what the routine of the packed segment 2 gave ('SEG2'), 0 if it is not called
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x52484B32
	.set PB_SIZE, 128
	.set FRAME, -(PB_SIZE + 8)	| the locals of a routine that makes a parameter block and a buffer of 8 bytes below its A6
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_REFNUM, 24
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
