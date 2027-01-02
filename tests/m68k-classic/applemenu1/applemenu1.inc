| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the classic Apple menu fixture applemenu1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _WaitNextEvent, 0xA860
	.set _NewMenu, 0xA931
	.set _AppendMenu, 0xA933
	.set _AddResMenu, 0xA94D
	.set _InsertMenu, 0xA935
	.set _DrawMenuBar, 0xA937
	.set _CountMItems, 0xA950
	.set _GetItem, 0xA946
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _PaintRect, 0xA8A2
	.set _FindWindow, 0xA92C
	.set _MenuSelect, 0xA93D

	.ifndef WIN_PROC
	.set WIN_PROC, 2		| the window definition: 2 (plainDBox), a box as large as the screen; 0 a document window
	.endif
	.ifndef WIN_TOP
	.set WIN_TOP, 0
	.endif
	.ifndef WIN_LEFT
	.set WIN_LEFT, 0
	.endif

	.ifndef FILE_ID
	.set FILE_ID, 128
	.endif

	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the program says it is ready
	.set HOLD_PASSES, 300		| event-loop passes of 6 ticks that wait for a mouse-down in the menu bar

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_R, -220			| the record, R_SIZE bytes
	.set G_PB, -348			| an HFS parameter block, 128 bytes
	.set G_EVENT, -364		| an EventRecord, 16 bytes
	.set G_WIN, -368		| the WindowPtr of the screen-sized window
	.set G_APPLE, -372		| the MenuHandle of the Apple menu
	.set G_RECT, -380		| a Rect
	.set BELOW_A5, 380
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to APPLE.m1 (when the program waits for the mouse) and APPLE.m2 (after MenuSelect)
	.set R_MAGIC, 0			| 'APM1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_COUNT, 6			| word: CountMItems of the Apple menu after AddResMenu
	.set R_SELECT, 8		| long: MenuSelect's result
	.set R_DOWNS, 12		| word: the mouse-downs in the menu bar
	.set R_ITEM1, 16		| Str31: GetItem of item 1
	.set R_ITEM2, 48		| Str31: GetItem of item 2
	.set R_SIZE, 80

	.set RECORD_MAGIC, 0x41504D31
	.set DRVR_TYPE, 0x44525652
	.set PLAIN_DBOX, 2
	.set MOUSE_DOWN, 1
	.set IN_MENU_BAR, 1
	.set WP_PORTRECT, 16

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
