| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the gmenu1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _GetResource, 0xA9A0
	.set _GetNamedResource, 0xA9A1
	.set _GetMenu, 0xA9BF
	.set _ResError, 0xA9AF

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
| The result record, written big-endian to the file GMENU1.result.
	.set R_MAGIC, 0			| 'GMN1'
	.set R_ERR_MISSING, 4		| word: ResError after GetResource of a resource of a type no file has (0), with -192 left before
	.set R_MENU, 6			| long: the MenuHandle GetMenu(1000) gave
	.set R_ERR_AFTER, 10		| word: ResError after that successful GetMenu (0)
	.set R_NOMENU, 12		| long: GetMenu(1234) gave, for a menu that does not exist (NIL)
	.set R_ERR_NOMENU, 16		| word: ResError after it (-192: the program has MENU resources, not this one)
	.set R_ERR_RES, 18		| word: ResError after a successful GetResource, with -192 left by the call before (0)
	.set R_ERR_NAMED, 20		| word: ResError after GetNamedResource of a name that does not exist (resNotFound, -192)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x474D4E31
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
