| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the classic screen window fixture cscreen2 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones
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
	.set _FrontWindow, 0xA924
	.set _FindWindow, 0xA92C
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _LocalToGlobal, 0xA870
	.set _WaitNextEvent, 0xA860
	.set _SendBehind, 0xA921
	.set _HideWindow, 0xA916
	.set _SelectWindow, 0xA91F
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _DragWindow, 0xA925
	.set _GrowWindow, 0xA92B
	.set _SizeWindow, 0xA91D
	.set _TrackGoAway, 0xA91E

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif
	.set SETTLE_PASSES, 30		| event-loop passes of 1 tick before the screen is read
	.set COLLECT_PASSES, 20		| event-loop passes of 1 tick in which the events of a change are collected

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.screenBits is at -126(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_SCREENBITS, -126
	.set G_R1, -300			| the record of the first part, R1_SIZE bytes
	.set G_R2, -460			| the record of the second part, R2_SIZE bytes
	.set G_R3, -492			| the record of the third part, R3_SIZE bytes
	.set G_PB, -620			| an HFS parameter block, 128 bytes
	.set G_EVENT, -636		| an EventRecord, 16 bytes
	.set G_PT, -640			| a Point
	.set G_WIN, -644		| a WindowPtr (FindWindow's VAR)
	.set BELOW_A5, 644
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| Record 1, written with the screen's pixels to CSCR2.p1 once the windows are made: the frames, the window list and FindWindow
	.set R1_MAGIC, 0		| 'CSC2'
	.set R1_STAGE, 4		| word: the number of the last step reached
	.set R1_SB, 6			| screenBits: baseAddr (long), rowBytes (word), bounds (4 words): 14 bytes
	.set R1_WINDOWS, 20		| 6 longs: the windows Z, D, R, X, P, S
	.set R1_LIST, 44		| 7 longs: FrontWindow, then each nextWindow, until NIL
	.set R1_FIND, 72		| FIND_COUNT FindWindow results: part (word), window (long)
	.set FIND_COUNT, 10
	.set R1_SIZE, 132
| Record 2, written with the screen's pixels to CSCR2.p2: the update and activate events after SendBehind(Z, NIL), the window list
| then, and the events after HideWindow(D). An event is its what (word), message (long) and modifiers (word).
	.set R2_SEND, 0			| 8 events
	.set R2_LIST, 64		| 7 longs
	.set R2_HIDE, 92		| 8 events
	.set EVENT_COUNT, 8
	.set R2_SIZE, 156
| Record 3, written to CSCR2.p3 after the mouse part (at most 3 mouse-downs): what the mouse did with window Z
	.set R3_DOWNS, 0		| word: the number of mouse-downs
	.set R3_PARTS, 2		| 3 words: FindWindow's part for each
	.set R3_GROW, 8			| long: GrowWindow's result
	.set R3_GOAWAY, 12		| word: TrackGoAway's result (the Boolean in the high byte)
	.set R3_ORIGIN, 14		| Point: LocalToGlobal of (0, 0) in Z
	.set R3_PORTRECT, 18		| Rect: Z's portRect
	.set R3_SIZE, 28

	.set RECORD_MAGIC, 0x43534332
	.set WIN_NEXT, 144		| WindowRecord.nextWindow
	.set PORT_RECT, 16		| GrafPort.portRect
	.set MOUSE_DOWN, 1
	.set UPDATE_EVT, 6
	.set ACTIVATE_EVT, 8
	.set IN_DRAG, 4
	.set IN_GROW, 5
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
