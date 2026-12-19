| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the strhandle1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _NewString, 0xA906
	.set _SetString, 0xA907
	.set _Munger, 0xA9E0
	.set _GetHandleSize, 0xA025
	.set _DisposeHandle, 0xA023

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -208		| the result record, RECORD_SIZE bytes
	.set G_PB, -344			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file STRHANDLE1.result.
	.set R_MAGIC, 0			| STH1
	.set R_HANDLE, 4		| long: 1 when NewString gave a handle
	.set R_SIZE_NEW, 8		| long: GetHandleSize of the new string handle
	.set R_LENGTH, 12		| long: the first byte of the handle's data (the length byte)
	.set R_MUNGER, 16		| long: the result of Munger replacing ^0 with a name
	.set R_SIZE_MUNGER, 20		| long: GetHandleSize after Munger
	.set R_DATA, 24			| 24 bytes: the first bytes of the handle's data after Munger
	.set R_SIZE_SET, 48		| long: GetHandleSize after SetString
	.set R_DISPOSE, 52		| word: the result of DisposeHandle
	.set RECORD_SIZE, 64
	.set RECORD_MAGIC, 0x53544831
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
