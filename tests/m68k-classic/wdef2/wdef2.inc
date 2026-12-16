| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window definition drawing fixture wdef2 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones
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
	.set _NewWindow, 0xA913
	.set _FindWindow, 0xA92C
	.set _SetPort, 0xA873
	.set _GetPort, 0xA874
	.set _LocalToGlobal, 0xA870
	.set _RectRgn, 0xA8DF
	.set _PaintRect, 0xA8A2
	.set _FrameRect, 0xA8A1
	.set _WaitNextEvent, 0xA860
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _DrawGrowIcon, 0xA904
	.set _TrackGoAway, 0xA91E
	.set _GetWMgrPort, 0xA910
	.set _SelectWindow, 0xA91F

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif
	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the screen is read

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| ApplScratch, the 12 bytes of low memory that belong to the application (Inside Macintosh volume I, "Summary of the Operating System
| Utilities"): the window definition function (wdef.s) counts each message 0 to 6 in a byte, notes in byte 7 how often a highlight draw
| (wDraw with a part code) came, and keeps the port of its last plain wDraw in the long at 8.
	.set SCRATCH, 0x0A78
	.set S_HILITE, 7
	.set S_PORT, 8
	.set MSG_DRAW, 0
	.set MSG_HIT, 1
	.set MSG_CALC, 2
	.set MSG_NEW, 3

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.screenBits is at -126(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_R1, -300			| the record, R1_SIZE bytes
	.set G_PB, -428			| an HFS parameter block, 128 bytes
	.set G_EVENT, -444		| an EventRecord, 16 bytes
	.set G_PT, -448			| a Point
	.set G_WIN, -452		| a WindowPtr (FindWindow's VAR)
	.set G_PORT, -456		| a GrafPtr (GetWMgrPort's VAR)
	.set G_RECT, -464		| a Rect
	.set BELOW_A5, 464
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written with the screen's pixels to WDEF2.r1
	.set R1_MAGIC, 0		| 'WDF2'
	.set R1_STAGE, 4		| word: the number of the last step reached
	.set R1_SB, 6			| screenBits: baseAddr (long), rowBytes (word), bounds (4 words): 14 bytes
	.set R1_WINDOWS, 20		| 2 longs: the windows A and B
	.set R1_SCRATCH, 28		| 12 bytes: ApplScratch (the definition's counters)
	.set R1_STRUC, 40		| 4 words: the bounds of A's strucRgn
	.set R1_CONT, 48		| 4 words: the bounds of A's contRgn
	.set R1_FIND, 56		| FIND_COUNT FindWindow results: part (word), window (long)
	.set FIND_COUNT, 7
	.set R1_WMGR, 98		| word: the pixels of the Window Manager port are the screen's (1), and the port the definition drew in is it (2)
	.set R1_DOWNS, 100		| word: the mouse-downs seen (the record of the mouse part, WDEF2.r2, starts here)
	.set R1_PART, 102		| word: FindWindow's part of the mouse-down
	.set R1_GOAWAY, 104		| word: TrackGoAway's result (the Boolean in the high byte)
	.set R1_HILITE, 106		| word: the definition's highlight draws after the mouse part
	.set R1_PMB, 108		| 4 words: the bounds of the pixel map of A's port
	.set R1_SIZE, 116

	.set RECORD_MAGIC, 0x57444632
	.set PORT_RECT, 16		| GrafPort.portRect
	.set MOUSE_DOWN, 1
	.set UPDATE_EVT, 6
	.set IN_GO_AWAY, 6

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
