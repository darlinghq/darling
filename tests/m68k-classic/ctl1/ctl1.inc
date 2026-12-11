| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the control drawing fixture ctl1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _NewPtrClear, 0xA31E
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _GetPixel, 0xA865
	.set _GetNextEvent, 0xA970
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _NewControl, 0xA954
	.set _HiliteControl, 0xA95D
	.set _DrawControls, 0xA969

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_R, -220			| the record header, R_SIZE bytes
	.set G_PB, -348			| an HFS parameter block, 128 bytes
	.set G_EVENT, -364		| an EventRecord, 16 bytes
	.set G_W, -368			| the WindowPtr
	.set G_B, -372			| the ControlHandle of the inactive scroll bar
	.set G_BUF, -376		| the pixels (a pointer)
	.set G_RECT, -384		| a Rect
	.set G_CTL, -388		| the last ControlHandle
	.set BELOW_A5, 388
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to CTL.r1: the header, then the pixels of the window's port (GetPixel) from local (0, 0) to (W - 1, H - 1),
| one bit a pixel (1 black), ROWBYTES a row, the leftmost pixel in the high bit
	.set R_MAGIC, 0			| 'CTL1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_WIDTH, 6			| word: W
	.set R_HEIGHT, 8		| word: H
	.set R_SIZE, 10
	.set PIX_W, 232
	.set PIX_H, 184
	.set ROWBYTES, PIX_W / 8
	.set PIX_SIZE, ROWBYTES * PIX_H

	.set RECORD_MAGIC, 0x43544C31
	.set DOCUMENT_PROC, 0
	.set PUSH_BUT_PROC, 0
	.set CHECK_BOX_PROC, 1
	.set RADIO_BUT_PROC, 2
	.set SCROLL_BAR_PROC, 16
	.set INACTIVE_PART, 255
	.set UPDATE_EVT, 6
	.set UPDATE_MASK, 0x0040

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
