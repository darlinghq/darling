| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Device Manager fixture devmgr2 (our own source, GNU as syntax for m68k-elf). _PBControl is the Operating System trap 0xA004
| (Inside Macintosh: Devices); the others are the generated trap words of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _PBControlSync, 0xA004
	.set _PBStatusSync, 0xA005
	.set _PBKillIOSync, 0xA006
	.set _PBControlAsync, 0xA404
	.set _PBKillIOAsync, 0xA406

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 304
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file DEVMGR2.result: a word for the result in D0 and a word for ioResult of each call.
	.set R_MAGIC, 0			| 'DEV2'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_C0, 8			| ioCRefNum -9 (the unit 8, which is empty), csCode 8: unitEmptyErr (-22)
	.set R_C1, 12			| ioCRefNum -1 (the unit 0): -22
	.set R_C2, 16			| ioCRefNum -48 (the unit 47, the last of the default table of 48): -22
	.set R_C3, 20			| ioCRefNum -49 (the unit 48): badUnitErr (-21)
	.set R_C4, 24			| ioCRefNum 5 (a positive number): -21
	.set R_C5, 28			| ioCRefNum -100: -21
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x44455632

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_CSCODE, 26
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
