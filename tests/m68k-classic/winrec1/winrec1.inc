| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window record fixture winrec1 (our own source, GNU as syntax for m68k-elf). Frames follow Inside Macintosh volume I
| "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _HLock, 0xA029
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewWindow, 0xA913
	.set _GetNewWindow, 0xA9BD
	.set _SetWRefCon, 0xA918
	.set _GetWRefCon, 0xA917
	.set _GetResource, 0xA9A0
	.set _LoadResource, 0xA9A2
	.set _GetWVariant, 0xA80A

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world
	.set G_QD_THEPORT, -4
	.set G_R, -240			| the record, R_SIZE bytes
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_W, -372			| a WindowPtr
	.set G_RECT, -380		| a Rect
	.set G_STORAGE, -540		| the storage of a window record (156 bytes)
	.set G_SP, -544			| the stack pointer before a call
	.set BELOW_A5, 544
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set DEF_PROC, 126		| windowDefProc in a WindowRecord

| The record, written to WREC.r1 (see code1.s)
	.set R_MAGIC, 0			| 'WRC1'
	.set R_STAGE, 4			| word
	.set R_STACK_OK, 6		| word: the standard definition popped its parameters (1)
	.set R_FIELD, 8			| windowDefProc of a window in storage, procID 4
	.set R_WDEF0, 12		| GetResource('WDEF', 0)
	.set R_HIT, 16			| what the definition of the field answered to wHit
	.set R_STORED, 20		| windowDefProc after the application stored STORED and called SetWRefCon
	.set R_REFCON, 24		| ... GetWRefCon
	.set R_TEMPLATE, 28		| windowDefProc of GetNewWindow(128, NIL), 'WIND' procID 8
	.set R_ROUNDED, 32		| windowDefProc of NewWindow(NIL, ..., rDocProc)
	.set R_WDEF1, 36		| GetResource('WDEF', 1)
	.set R_VARIANT, 40		| word: GetWVariant of the window in storage
	.set R_VARIANT_STACK, 42	| word: GetWVariant popped its parameter (1)
	.set R_SIZE, 44

	.set RECORD_MAGIC, 0x57524331
	.set STORED, 0x00012345
	.set REFCON, 7
	.set PROC_DOC, 4
	.set PROC_ROUNDED, 16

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
