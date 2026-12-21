| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the openrf1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _InitCursor, 0xA850
	.set _NewWindow, 0xA913
	.set _OpenResFile, 0xA997
	.set _OpenRFPerm, 0xA9C4
	.set _CloseResFile, 0xA99A
	.set _ResError, 0xA9AF
	.set _CurResFile, 0xA994
	.set _UseResFile, 0xA998
	.set _CountResources, 0xA99C

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file OPENRF1.result.
	.set R_MAGIC, 0			| 'ORF1'
	.set R_REF, 4			| word: the reference number OpenRFPerm gave for a file of the default directory that has a resource fork (not -1)
	.set R_ERR, 6			| word: ResError after it (0)
	.set R_REF2, 8			| word: what OpenResFile gave for a file that is not there (-1)
	.set R_ERR2, 10			| word: ResError after that (fnfErr, -43)
	.set R_REF3, 12			| word: what OpenResFile gave for the same file, whose resource fork OpenRFPerm opened already (the same number)
	.set R_APP, 14			| word: CurResFile at the start (the application)
	.set R_CUR, 16			| word: CurResFile after the second open, made after UseResFile put the application back (the application)
	.set R_CNT1, 18			| word: CountResources of STR  after the first open
	.set R_CNT2, 20			| word: CountResources of STR  after the second open (the same: the fork is in the chain once)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4F524631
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
