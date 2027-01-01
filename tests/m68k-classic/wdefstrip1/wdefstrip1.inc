| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the menu strip fixture wdefstrip1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _NewMenu, 0xA931
	.set _AppendMenu, 0xA933
	.set _InsertMenu, 0xA935
	.set _DrawMenuBar, 0xA937
	.set _NewHandle, 0xA122
	.set _StripAddress, 0xA055
	.set _GetNextEvent, 0xA970

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The window record (Inside Macintosh: Macintosh Toolbox Essentials, "The Window Record")
	.set W_STRUC_RGN, 114
	.set W_CONT_RGN, 118
	.set W_DEF_PROC, 126
	.set WINDOW_RECORD, 156
	.set RGN_BBOX_TOP, 2		| rgnSize, then rgnBBox (top, left, bottom, right)

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -340		| the result record, RECORD_SIZE bytes
	.set G_SAVED_DEF, -344		| windowDefProc of A as it was made
	.set G_EVENT, -360		| an event record (16 bytes)
	.set G_WINDOW_A, -720		| the storage of window A (156 bytes)
	.set G_WINDOW_B, -880		| the storage of window B
	.set G_WINDOW_C, -884		| window C (no storage of the program's)
	.set G_OWN_DEF, -888		| the handle of the program's own definition
	.set BELOW_A5, 900
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file WDSTRIP1.result: each "gap" is the top of the content less the top of the structure
| (the title bar, and the menu strip when the window carries it).
	.set R_MAGIC, 0			| 'WDS1'
	.set R_STAGE, 4			| word: 6 at the end
	.set R_GAP_A, 6			| word: window A, a document window
	.set R_GAP_B, 8			| word: window B, a window of the program's own 'WDEF' resource
	.set R_GAP_A_OWN, 10		| word: window A after the program stored a definition of its own in windowDefProc
	.set R_GAP_A_BACK, 12		| word: window A with its own windowDefProc stored back
	.set R_GAP_C, 14		| word: window C, a document window made without storage of the program's (its record is the system's)
	.set R_GAP_C_OWN, 16		| word: window C after the program stored a definition of its own in windowDefProc
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x57445331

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
