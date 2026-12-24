| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the preload fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); register calls follow Inside Macintosh volume II, "The Memory Manager".
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _NewPtr, 0xA11E
	.set _SetPtrSize, 0xA020
	.set _GetPtrSize, 0xA021
	.set _GetResource, 0xA9A0

| The jump table: A5 offset of the table (CODE 0 header), entry 0 is main (segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set PTR_BYTES, 4000
	.set GROWN_BYTES, 12000
	.set RES_TYPE, 0x44415441	| 'DATA'
	.set RES_ID, 128

| The A5 world.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PRELD1.result.
	.set R_MAGIC, 0			| 'PRL1'
	.set R_PTR, 4			| long: the nonrelocatable block made before the resource was asked for
	.set R_RES, 8			| long: where the resource's data is
	.set R_ERR, 12			| word: what SetPtrSize gave in D0 for growing the block to GROWN_BYTES
	.set R_SIZE, 14			| word: GetPtrSize of the block afterwards
	.set R_GOT, 16			| word: 1 when GetResource gave a handle
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x50524C31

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
