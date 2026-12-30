| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the port region fixture portrgn1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _OpenPort, 0xA86F
	.set _ClosePort, 0xA87D
	.set _OpenCPort, 0xAA00
	.set _NewHandle, 0xA122
	.set _GetHandleSize, 0xA025
	.set _NewRgn, 0xA8D8
	.set _SetRectRgn, 0xA8DE
	.set _RectRgn, 0xA8DF
	.set _UnionRgn, 0xA8E5
	.set _EraseRect, 0xA8A3
	.set _PaintRect, 0xA8A2
	.set _GetPixel, 0xA865

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -440			| an HFS parameter block, 128 bytes
	.set G_RECORD, -560 - 88		| the result record, RECORD_SIZE bytes
	.set G_PORT, -760		| the GrafPort of OpenPort, 108 bytes
	.set G_CPORT, -880		| the CGrafPort of OpenCPort, 108 bytes
	.set BELOW_A5, 900
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set G_GUARD, -300 - 4		| the handle of the guard block
	.set G_RGN_A, -300 - 8
	.set G_RGN_B, -300 - 12

| The result record, written big-endian to the file PORTRGN1.result: a header and one row for each of the two ports.
	.set R_MAGIC, 0			| 'PRG1'
	.set R_STAGE, 4			| word
	.set R_PORTS, 8
	.set ROW_VIS_SIZE, 0		| long: GetHandleSize(visRgn) as the port was opened
	.set ROW_CLIP_SIZE, 4		| long: the same for clipRgn
	.set ROW_CLIP_GROWN, 8		| long: GetHandleSize(clipRgn) after UnionRgn made it two rectangles
	.set ROW_CLIP_BBOX, 12		| 4 words: its rgnBBox
	.set ROW_VIS_BBOX, 20		| 4 words: visRgn's rgnBBox after RectRgn
	.set ROW_GUARD_BAD, 28		| long: bytes of the block allocated after the port that no longer hold what was written
	.set ROW_SIZE, 32
	.set R_DRAW, R_PORTS + 2 * ROW_SIZE	| for each port 4 bytes: pixels after drawing with a visRgn and a clipRgn that the program set
	.set RECORD_SIZE, R_DRAW + 8
	.set RECORD_MAGIC, 0x50524731
	.set GUARD_BYTES, 512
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
