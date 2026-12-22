| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window list fixture winlist1 (our own source, GNU as syntax for m68k-elf). Frames follow Inside Macintosh volume I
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

| The record, written to WLST.r1: longs
	.set R_MAGIC, 0			| 'WLS1'
	.set R_STAGE, 4			| word
	.set R_A, 8			| the storage of window A
	.set R_B, 12			| window B (NewWindow with NIL), made in front of A
	.set R_LIST1, 16		| WindowList with B in front
	.set R_NEXTB1, 20		| nextWindow of B
	.set R_NEXTA1, 24		| nextWindow of A
	.set R_LIST2, 28		| WindowList after BringToFront(A)
	.set R_NEXTA2, 32
	.set R_NEXTB2, 36
	.set R_LIST3, 40		| WindowList after DisposeWindow(B)
	.set R_NEXTA3, 44
	.set R_SIZE, 48

	.set RECORD_MAGIC, 0x574C5331
	.set PROC_DOC, 4
	.set NEXT_WINDOW, 144
	.set LM_WindowList, 0x9D6
	.set _BringToFront, 0xA920
	.set _DisposeWindow, 0xA914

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
