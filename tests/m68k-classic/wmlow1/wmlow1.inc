| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Window Manager low-level routines fixture wmlow1 (our own source, GNU as syntax for m68k-elf). Trap words are the
| generated ones of tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _GetNextEvent, 0xA970
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _NewRgn, 0xA8D8
	.set _RectRgn, 0xA8DF
	.set _PtInRgn, 0xA8E8
	.set _CalcVis, 0xA909
	.set _CalcVisBehind, 0xA90A
	.set _PaintOne, 0xA90C
	.set _PaintBehind, 0xA90D
	.set _CheckUpdate, 0xA911
	.set _SetPort, 0xA873
	.set _InvalRect, 0xA928

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_R, -200			| the record, R_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_EVENT, -344		| an EventRecord, 16 bytes
	.set G_A, -348			| WindowPtr A, behind
	.set G_B, -352			| WindowPtr B, in front, over part of A
	.set G_RGN, -356		| a RgnHandle (global coordinates: all of A and B)
	.set G_RECT, -364		| a Rect
	.set BELOW_A5, 364
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The record, written to WMLOW.r1. A word per step: 1 when the check holds (see code1.s).
	.set R_MAGIC, 0			| 'WML1'
	.set R_STAGE, 4			| word: the number of the last step reached
	.set R_OPEN_A, 6		| CalcVis(A): PtInRgn of a point of A that no window covers
	.set R_COVERED_A, 8		| CalcVis(A): PtInRgn of a point of A under B
	.set R_BEHIND_OPEN, 10		| after CalcVisBehind(A, rgn): the same two
	.set R_BEHIND_COVERED, 12
	.set R_ONE_A, 14		| after PaintOne(A, rgn): update events for A
	.set R_ONE_B, 16		| ... and for B
	.set R_BEHIND_A, 18		| after PaintBehind(B, rgn): update events for A
	.set R_BEHIND_B, 20		| ... and for B
	.set R_DESK, 22			| PaintOne(NIL, rgn) came back
	.set R_CHECK_B, 24		| CheckUpdate finds the front invalid window first
	.set R_CHECK_A, 26		| then the one behind it
	.set R_CHECK_NONE, 28		| then returns FALSE
	.set R_CYCLE_EVENT, 30		| CheckUpdate names A for the update-cycle checks
	.set R_CYCLE_IN, 32		| BeginUpdate keeps a point in the invalid area visible
	.set R_CYCLE_OUT, 34		| and clips a visible point outside it
	.set R_CYCLE_EMPTY, 36		| BeginUpdate clears the old update region
	.set R_CYCLE_RESTORE, 38	| EndUpdate restores the visible region
	.set R_CYCLE_PRESERVE, 40	| invalidation during the update remains afterwards
	.set R_SIZE, 42

	.set RECORD_MAGIC, 0x574D4C31
	.set DOCUMENT_PROC, 0
	.set WP_VISRGN, 24
	.set WP_UPDATERGN, 122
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
