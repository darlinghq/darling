| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the region-handle fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _OpenPort, 0xA86F
	.set _SetPortBits, 0xA875
	.set _NewRgn, 0xA8D8
	.set _DisposeRgn, 0xA8D9
	.set _RectRgn, 0xA8DF
	.set _OffsetRgn, 0xA8E0
	.set _PaintRgn, 0xA8D3
	.set _HGetState, 0xA069

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.black is at -20(A5).
	.set G_QD_THEPORT, -4
	.set G_QD_BLACK, -20
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_PORT, -416		| a GrafPort, 108 bytes
	.set G_BITS, -432		| a BitMap, 14 bytes
	.set G_BUF, -688		| the application's own 1-bit image: 64 pixels (8 bytes) a row, 32 rows
	.set G_RGN, -692		| the region handle
	.set BELOW_A5, 692
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set BUF_ROWBYTES, 8
	.set BUF_ROWS, 32

| The result record, written big-endian to the file RGN1.result.
	.set R_MAGIC, 0			| 'RGN1'
	.set R_FLAGS, 4			| word: bit 0 the handle is not NIL, 1 the lock bit set with BSET reads back after PaintRgn, 2 it is clear after BCLR
	.set R_SIZE, 6			| word: rgnSize read through the handle
	.set R_BBOX, 8			| 4 words: rgnBBox after RectRgn, read through the handle
	.set R_ROW4, 16			| long: bytes 0 to 3 of row 4 after PaintRgn (lock bit set)
	.set R_ROW3, 20			| long: bytes 0 to 3 of row 3 (outside the region)
	.set R_BBOX2, 24		| 4 words: rgnBBox after OffsetRgn, read through the handle
	.set R_ROW6A, 32		| long: bytes 0 to 3 of row 6 after the second PaintRgn (lock bit clear)
	.set R_ROW6B, 36		| long: bytes 4 to 7 of row 6
	.set R_STATE, 40		| word: HGetState of the handle with the lock bit set by BSET (the state byte in its low half)
	.set RECORD_SIZE, 44
	.set RECORD_MAGIC, 0x52474E31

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
