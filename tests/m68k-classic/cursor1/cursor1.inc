| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the cursor fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _WaitNextEvent, 0xA860
	.set _GetMouse, 0xA972
	.set _PtInRect, 0xA8AD
	.set _FrontWindow, 0xA924
	.set _SetCursor, 0xA851
	.set _InitCursor, 0xA850
	.set _NewCWindow, 0xAA45
	.set _SetPort, 0xA873
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _GetCursor, 0xA9B9
	.set _GetCCursor, 0xAA1B
	.set _SetCCursor, 0xAA1C

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world: the QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_ARROW, -108		| qd.arrow, a Cursor of 68 bytes
	.set G_EVENT, -192		| an EventRecord, 16 bytes
	.set G_POINT, -200		| a Point
	.set G_RECT, -216		| a Rect, 8 bytes
	.set BELOW_A5, 256
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
