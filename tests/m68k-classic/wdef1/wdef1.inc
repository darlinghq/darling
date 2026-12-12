| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window definition fixture wdef1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _NewWindow, 0xA913
	.set _GetNewWindow, 0xA9BD
	.set _DisposeWindow, 0xA914

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| ApplScratch, the 12 bytes of low memory that belong to the application (Inside Macintosh volume I, "Summary of the Operating System
| Utilities"): the window definition function of 'WDEF' 128 (wdef.s) counts each message 0 to 6 in a byte, and keeps the variation code
| and the window of its last wNew message.
	.set SCRATCH, 0x0A78
	.set S_VARCODE, 7		| byte: the variation code of the last wNew
	.set S_WINDOW, 8		| long: the window of the last wNew
	.set MSG_NEW, 3
	.set MSG_DISPOSE, 4

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_R, -240			| the record, R_SIZE bytes
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_W, -372			| a WindowPtr
	.set G_RECT, -380		| a Rect
	.set G_STORAGE, -540		| the storage of a window record (156 bytes)
	.set BELOW_A5, 540
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to WDEF.r1 (see code1.s)
	.set R_MAGIC, 0			| 'WDF1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_NEW_OK, 6		| NewWindow(NIL, ..., procID 128 * 16 + 5) gave a window
	.set R_NEW_COUNT, 8		| ... and the definition got wNew this many times
	.set R_VARCODE, 10		| ... with this variation code
	.set R_NEW_PTR, 12		| ... and this window is the one NewWindow returned (1)
	.set R_DISPOSE_COUNT, 14	| DisposeWindow of it: wDispose this many times
	.set R_STORAGE_OK, 16		| NewWindow(storage, ..., 128 * 16 + 2): the storage is the window (1)
	.set R_STORAGE_PTR, 18		| ... and wNew got the storage (1)
	.set R_GETNEW_OK, 20		| GetNewWindow(128): 'WIND' 128 names the definition: a window (1)
	.set R_GETNEW_COUNT, 22		| ... and wNew counted for it
	.set R_RDOC_OK, 24		| NewWindow(NIL, ..., rDocProc): a window (1)
	.set R_SIZE, 26

	.set RECORD_MAGIC, 0x57444631
	.set PROC_OWN, 128 * 16 + 5
	.set PROC_OWN_STORAGE, 128 * 16 + 2
	.set RDOC_PROC, 16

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
