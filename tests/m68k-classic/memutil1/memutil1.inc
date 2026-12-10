| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Memory Manager Utilities fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetHandleSize, 0xA025
	.set _HandToHand, 0xA9E1
	.set _PtrToXHand, 0xA9E2
	.set _PtrToHand, 0xA9E3
	.set _HandAndHand, 0xA9E4
	.set _PtrAndHand, 0xA9EF
	.set _Pack7, 0xA9EE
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
	.set G_SRC, -208		| 16 bytes of source data
	.set G_STR, -272		| a Str255 buffer is 256 bytes: only the first part is used
	.set BELOW_A5, 560
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file MUTIL1.result.
	.set R_MAGIC, 0			| 'MUT1'
	.set R_P2H_SIZE, 4		| word: GetHandleSize of PtrToHand's handle
	.set R_P2H_DATA, 6		| 8 bytes: its contents
	.set R_H2H_SIZE, 14		| word: the size of HandToHand's copy
	.set R_H2H_DATA, 16		| 8 bytes: its contents
	.set R_H2H_DIFF, 24		| word: 1 if the copy is another handle
	.set R_PAH_SIZE, 26		| word: the size after PtrAndHand of 2 bytes
	.set R_PAH_DATA, 28		| 10 bytes
	.set R_HAH_SIZE, 38		| word: the size after HandAndHand of the first handle (8 bytes)
	.set R_P2X_SIZE, 40		| word: the size after PtrToXHand of 5 bytes into the first handle
	.set R_NIL_ERR, 42		| word: the error of HandToHand on a NIL handle
	.set R_NUM2STR, 44		| 8 bytes: NumToString of -12345
	.set R_STR2NUM, 52		| long: StringToNum of "-4321"
	.set R_ERRS, 56			| word: the sum of the errors of the successful calls
	.set RECORD_SIZE, 60
	.set RECORD_MAGIC, 0x4D555431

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
