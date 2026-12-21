| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the window picture fixture winpic1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal,
| MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91): a Point is passed by value as one long (v then h).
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
	.set _ShowHide, 0xA908
	.set _SetPort, 0xA873
	.set _OpenPicture, 0xA8F3
	.set _ClosePicture, 0xA8F4
	.set _PaintRect, 0xA8A2
	.set _GetPixel, 0xA865
	.set _InvalRect, 0xA928
	.set _WaitNextEvent, 0xA860
	.set _SetWindowPic, 0xA92E
	.set _GetWindowPic, 0xA92F

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_WIN, -174			| the window pointer
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_EVENT, -204		| an EventRecord, 16 bytes
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 304
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file WINPIC1.result.
	.set R_MAGIC, 0			| 'WPC1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_GET0, 8			| long: GetWindowPic of a new window (0)
	.set R_PIC, 12			| long: the picture handle given to SetWindowPic
	.set R_GET1, 16			| long: GetWindowPic after SetWindowPic (the same handle)
	.set R_UPD1, 20			| word: update events that came while the window with a picture was shown
	.set R_PXIN, 22			| word: GetPixel inside the painted rectangle of the picture (1)
	.set R_PXOUT, 24		| word: GetPixel outside it (0)
	.set R_UPD2, 26			| word: update events after SetWindowPic(window, NIL) and InvalRect (at least 1)
	.set R_PXCTL, 32		| word: GetPixel inside the rectangle after the program painted it itself (1)
	.set R_GET2, 28			| long: GetWindowPic after SetWindowPic(window, NIL) (0)
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x57504331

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
