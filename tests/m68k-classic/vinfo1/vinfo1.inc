| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the volume information fixture vinfo1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _GetVInfo, 0xA007
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_HPB, -300		| an HFS parameter block, 128 bytes, for writing the result file
	.set G_PB, -500			| the 64-byte parameter block of PBGetVInfo, followed by the 128 guard bytes that must stay as they are
	.set G_GUARD, G_PB + 64
	.set G_RECORD, -560		| the result record, RECORD_SIZE bytes
	.set G_NAME, -640		| a 64-byte buffer for the volume name
	.set BELOW_A5, 660
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set GUARD_SIZE, 128
	.set GUARD_FILL, 0xA5

| The result record, written big-endian to the file VINFO1.result. Two cases: the default volume (ioVolIndex 0) and the first volume by index (ioVolIndex 1).
	.set R_MAGIC, 0			| 'VIN1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_A, 6			| case A: error word, guard bytes that changed (word), ioVRefNum (word), ioVAlBlkSiz (long), ioVNmAlBlks (word): 12 bytes
	.set R_B, 18			| case B: the same 12 bytes
	.set R_NAME_B, 30		| word: the length byte of the name that case B wrote
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x56494E31

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_VOLINDEX, 28
	.set IO_NMALBLKS, 46
	.set IO_ALBLKSIZ, 48
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
