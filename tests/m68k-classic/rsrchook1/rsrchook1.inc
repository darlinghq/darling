| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the rsrchook1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _GetResource, 0xA9A0
	.set _NewHandle, 0xA122
	.set _GetOSTrapAddress, 0xA346
	.set _SetOSTrapAddress, 0xA247

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_CALLS, -184		| long: how many times the hook ran
	.set G_OLD, -188		| long: the routine that was in the $A0FC vector before the hook
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file RSRCHOOK1.result.
	.set R_MAGIC, 0			| 'RH01'
	.set R_CALLS, 4			| long: the number of calls of the hook (3)
	.set R_H1, 8			| long: the handle GetResource('TEST', 128) gave (not NIL)
	.set R_B1, 12			| byte: the first byte of that resource after the call (0x5A: the hook changed it in place)
	.set R_L2, 16			| long: the first four bytes of the resource 'TEST' 129 after the call (the handle the hook put in the reference)
	.set R_B3, 20			| byte: the first byte of 'TEST' 130 (0x43: the hook chained to the default routine, which changes nothing)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x52483031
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
