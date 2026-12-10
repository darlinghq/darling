| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the system font fixture sysfont1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _InsertMenu, 0xA935
	.set _DrawMenuBar, 0xA937
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _TextFont, 0xA887
	.set _TextSize, 0xA88A
	.set _GetFontInfo, 0xA88B
	.set _StringWidth, 0xA88C
	.set _GetFName, 0xA8FF
	.set _GetFNum, 0xA900

	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the screen is read

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.screenBits is at -126(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_R, -280			| the record, R_SIZE bytes
	.set G_PB, -408			| an HFS parameter block, 128 bytes
	.set G_EVENT, -424		| an EventRecord, 16 bytes
	.set G_WIN, -428		| the WindowPtr of the hidden window
	.set G_NAME, -684		| a Str255 for GetFontName
	.set BELOW_A5, 684
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written with the screen's pixels after it to SYSF1.m1 once the menu bar is drawn
	.set R_MAGIC, 0			| 'SYF1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_SB, 6			| screenBits: baseAddr (long), rowBytes (word), bounds (4 words): 14 bytes
	.set R_MBAR, 20			| word: MBarHeight
	.set R_SYSFAM, 22		| word: the low-memory global SysFontFam
	.set R_FNUM, 24			| word: GetFNum of the name GetFontName(0) gave
	.set R_INFO, 26			| FontInfo of TextFont(0), TextSize(12): ascent, descent, widMax, leading
	.set R_WIDTH, 34		| word: StringWidth("File") in that font
	.set R_NAME, 36			| the first 32 bytes of GetFontName(0)'s Pascal string
	.set R_SIZE, 68

	.set RECORD_MAGIC, 0x53594631
	.set LM_MBarHeight, 0xBAA
	.set LM_SysFontFam, 0xBA6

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
