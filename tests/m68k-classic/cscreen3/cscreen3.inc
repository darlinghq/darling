| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the classic screen menu bar fixture cscreen3 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones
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
	.set _MenuKey, 0xA93E
	.set _HiliteMenu, 0xA938
	.set _FlashMenuBar, 0xA94C

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif
	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the screen is read

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.screenBits is at -126(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_R, -200			| the record, R_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_EVENT, -344		| an EventRecord, 16 bytes
	.set G_WIN, -348		| a WindowPtr (FindWindow's VAR)
	.set BELOW_A5, 348
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written with the screen's pixels after it to CSCR3.m1 (the menu bar drawn), CSCR3.m2 (after MenuSelect), CSCR3.m3
| (after FlashMenuBar(0)) and CSCR3.m4 (after a second FlashMenuBar(0), HiliteMenu(0) and MenuKey)
	.set R_MAGIC, 0			| 'CSC3'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_SB, 6			| screenBits: baseAddr (long), rowBytes (word), bounds (4 words): 14 bytes
	.set R_MBAR, 20			| word: MBarHeight
	.set R_FIND, 22			| word: FindWindow's part at (5, 30)
	.set R_SELECT, 24		| long: MenuSelect's result
	.set R_KEY, 28			| long: MenuKey('q')'s result
	.set R_DOWNS, 32		| word: the mouse-downs in the menu bar
	.set R_SIZE, 36

	.set RECORD_MAGIC, 0x43534333
	.set LM_MBarHeight, 0xBAA
	.set MOUSE_DOWN, 1
	.set IN_MENU_BAR, 1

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
