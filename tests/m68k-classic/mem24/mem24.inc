| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the 24-bit heap fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _NewHandle, 0xA122
	.set _NewPtr, 0xA11E
	.set _DisposeHandle, 0xA023
	.set _HLock, 0xA029
	.set _HUnlock, 0xA02A
	.set _HPurge, 0xA049
	.set _HGetState, 0xA069
	.set _GetHandleSize, 0xA025
	.set _SetHandleSize, 0xA024
	.set _GetPtrSize, 0xA021
	.set _FreeMem, 0xA01C
	.set _BlockMove, 0xA02E
	.set _StripAddress, 0xA055
	.set _GetResource, 0xA9A0
	.set _Get1Resource, 0xA81F
	.set _SetResLoad, 0xA99B
	.set _NewEmptyHandle, 0xA166
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -180		| the result record, RECORD_SIZE bytes
	.set G_PB, -324			| an HFS parameter block, 128 bytes
	.set G_BIG, -328		| long: the handle of the request that purges
	.set BELOW_A5, 328
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MEM24.result.
	.set R_MAGIC, 0			| 'MM24'
	.set R_H_HIGH, 4		| word: the high word of the address of a new handle (below 16 MiB: under 0x0100)
	.set R_MASTER_LOCK, 6		| word: the high byte of the master pointer after HLock
	.set R_HSTATE_LOCK, 8		| word: HGetState after HLock
	.set R_HSTATE_BSET, 10		| word: HGetState after the program did BSET #6 on the master pointer
	.set R_HSTATE_BCLR, 12		| word: HGetState after BCLR #7 on the master pointer
	.set R_PURGED_NIL, 14		| word: 1 when the master pointer of a purged handle is NIL
	.set R_PURGED_STATE, 16		| word: HGetState of the purged handle (the purgeable bit stays)
	.set R_LOCKED_KEPT, 18		| word: 1 when a locked purgeable handle was not purged
	.set R_DEREF, 20		| long: a long written and read back through the dereferenced handle, whose high byte holds flags
	.set R_BLOCKMOVE, 24		| long: BlockMove from the pointer with flags
	.set R_STRIP, 28		| long: StripAddress(0xFF123456)
	.set R_RES_DATA, 32		| long: the first long of a resource, read through its handle
	.set R_RES_STATE, 36		| word: the resource bit of HGetState of the resource handle
	.set R_RES_SIZE, 38		| word: GetHandleSize of the resource handle
	.set R_GROW, 40			| long: the first long after SetHandleSize grew the handle
	.set R_FREE_OK, 44		| word: 1 when FreeMem is positive
	.set R_PTRSIZE, 46		| word: GetPtrSize
	.set R_EMPTY_MEMERR, 48		| word: MemErr after a resource is got with SetResLoad(false)
	.set RECORD_SIZE, 52
	.set RECORD_MAGIC, 0x4D4D3234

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
