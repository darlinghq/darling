| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the point fixture pt1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal,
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
	.set _SetPt, 0xA880
	.set _AddPt, 0xA87E
	.set _SubPt, 0xA87F
	.set _EqualPt, 0xA881
	.set _PtToAngle, 0xA8C3

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -170		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 304
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PT1.result.
	.set R_MAGIC, 0			| 'PT1 '
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_SET, 8			| long: SetPt(pt, 40, -7): v then h as the Point is in memory (v = -7, h = 40)
	.set R_ADD, 12			| long: AddPt((1, 2), pt of (10, 20)) as h, v: (11, 22)
	.set R_SUB, 16			| long: SubPt((1, 2), pt of (10, 20)): (9, 18)
	.set R_EQ, 20			| word: EqualPt of the two equal points (1), word: of two different points (0)
	.set R_ANGLES, 22		| five words: top, right, bottom, left and top-right angles of a non-square rectangle
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x50543120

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
