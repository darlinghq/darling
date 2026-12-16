| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Window Manager port fixture wmgr1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _NewWindow, 0xA913
	.set _SizeWindow, 0xA91D
	.set _GetNextEvent, 0xA970
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _PtInRgn, 0xA8E8
	.set _EqualRgn, 0xA8E3
	.set _GetWMgrPort, 0xA910
	.set _ClipAbove, 0xA90B
	.set _SaveOld, 0xA90E
	.set _DrawNew, 0xA90F

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| Low-memory globals (Inside Macintosh volume I, Window Manager, "Summary"): WMgrPort and GrayRgn
	.set LM_WMGRPORT, 0x09DE
	.set LM_GRAYRGN, 0x09EE

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1); screenBits is 122 bytes below
| thePort, its bounds 6 bytes into it.
	.set G_QD_THEPORT, -4
	.set G_QD_SCREEN_BOUNDS, -4 - 122 + 6
	.set G_R, -200			| the record, R_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_EVENT, -344		| an EventRecord, 16 bytes
	.set G_A, -348			| WindowPtr A, behind
	.set G_B, -352			| WindowPtr B, in front, over part of A
	.set G_PORT, -356		| the Window Manager port
	.set G_RECT, -364		| a Rect
	.set BELOW_A5, 364
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to WMGR.r1. A word per check: 1 when it holds (see code1.s).
	.set R_MAGIC, 0			| 'WMP1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_PORT, 6			| GetWMgrPort gave a port
	.set R_LOWMEM, 8		| ... which WMgrPort names
	.set R_RECT, 10			| ... whose portRect is screenBits.bounds
	.set R_VIS, 12			| ... and whose visRgn equals GrayRgn
	.set R_B_IN_B, 14		| ClipAbove(B): a point of B is in the clipRgn
	.set R_B_DESK, 16		| ... and a point of the desktop
	.set R_A_IN_B, 18		| ClipAbove(A): a point of B (in front of A) is in the clipRgn (0 expected)
	.set R_A_IN_A, 20		| ... a point of A that B does not cover
	.set R_A_DESK, 22		| ... a point of the desktop
	.set R_DRAWNEW_A, 24		| SaveOld(A), SizeWindow(A, ..., FALSE), DrawNew(A, TRUE): update events for A
	.set R_DRAWNEW_DONE, 26		| SaveOld(B), DrawNew(B, FALSE) came back
	.set R_SIZE, 28

	.set RECORD_MAGIC, 0x574D5031
	.set DOCUMENT_PROC, 0
	.set GP_PORTRECT, 16
	.set GP_VISRGN, 24
	.set GP_CLIPRGN, 28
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
