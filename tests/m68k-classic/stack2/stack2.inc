| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window focus fixture stack2 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _WaitNextEvent, 0xA860
	.set _FindWindow, 0xA92C

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_EVENT, -316		| an EventRecord, 16 bytes
	.set BELOW_A5, 320
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file STACK2.result after the click: the mouse-down event the application got in the part of the back window
| that the front window does not cover (what FindWindow says, which window it names and which is FrontWindow), and the window list before and after.
	.set R_MAGIC, 0			| 'STK2'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_A, 8			| long: window A, in front of all the windows
	.set R_B, 12			| long: window B, behind A (made with behind NIL)
	.set R_CODE, 16			| word: FindWindow's result for the click (3: inContent)
	.set R_FOUND, 18		| word: 1 if a mouse-down event came
	.set R_WIN, 20			| long: the window FindWindow named
	.set R_FRONT, 24		| long: FrontWindow after the click
	.set RECORD_SIZE, 28
	.set RECORD_MAGIC, 0x53544B32
	.set WIN_NEXT, 144		| WindowRecord.nextWindow

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
