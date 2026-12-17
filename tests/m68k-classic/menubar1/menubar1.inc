| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window-less menu bar fixture menubar1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones
| of tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _FindWindow, 0xA92C
	.set _WaitNextEvent, 0xA860
	.set _NewMenu, 0xA931
	.set _AppendMenu, 0xA933
	.set _InsertMenu, 0xA935
	.set _DrawMenuBar, 0xA937
	.set _MenuSelect, 0xA93D
	.set _HiliteMenu, 0xA938

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 400
	.endif

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals (206 bytes) end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_R, -240			| the record, R_SIZE bytes (below the 206 bytes of the QuickDraw globals)
	.set G_PB, -368			| an HFS parameter block, 128 bytes
	.set G_EVENT, -384		| an EventRecord, 16 bytes
	.set G_WIN, -388		| a WindowPtr (FindWindow's VAR)
	.set BELOW_A5, 388
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to MBAR1.out
	.set R_MAGIC, 0			| 'MBR1'
	.set R_STAGE, 4			| word: 1 menus made, 2 a mouse-down seen, 3 MenuSelect returned
	.set R_FIND, 6			| word: FindWindow's part for the point of the first mouse-down
	.set R_SELECT, 8		| long: MenuSelect's result
	.set R_DOWNS, 12		| word: the mouse-downs seen
	.set R_WHERE, 14		| long: the point of the first mouse-down (v, h)
	.set R_SIZE, 18

	.set RECORD_MAGIC, 0x4D425231
	.set MOUSE_DOWN, 1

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
