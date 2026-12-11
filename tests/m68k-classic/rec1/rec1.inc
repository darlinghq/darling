| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the record-handle fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _PaintRect, 0xA8A2
	.set _OpenPicture, 0xA8F3
	.set _ClosePicture, 0xA8F4
	.set _KillPicture, 0xA8F5
	.set _DrawPicture, 0xA8F6
	.set _GetHandleSize, 0xA025
	.set _TENew, 0xA9D2
	.set _TEDispose, 0xA9CD
	.set _TESetText, 0xA9CF
	.set _TEGetText, 0xA9CB

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_PORT, -416		| a GrafPort, 108 bytes
	.set G_BITS, -432		| a BitMap, 14 bytes
	.set G_BUF, -688		| the application's own 1-bit image: 64 pixels (8 bytes) a row, 32 rows
	.set G_PIC, -692		| the PicHandle
	.set G_TE, -696			| the TEHandle
	.set BELOW_A5, 696
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set BUF_ROWBYTES, 8
	.set BUF_ROWS, 32

| TERec (Inside Macintosh: Text, TextEdit): teLength at 60, hText at 62
	.set TE_LENGTH, 60
	.set TE_HTEXT, 62

| The result record, written big-endian to the file REC1.result.
	.set R_MAGIC, 0			| 'REC1'
	.set R_FLAGS, 4			| word: bit 0 the PicHandle is not NIL, 1 its lock bit set with BSET reads back after DrawPicture, 2 the TEHandle is
					| not NIL, 3 its lock bit reads back after TESetText, 4 TEGetText gave hText, 5 the lock bit of hText reads back after TEGetText
	.set R_PICSIZE, 6		| word: picSize read through the PicHandle
	.set R_PICFRAME, 8		| 4 words: picFrame read through the PicHandle
	.set R_PICBYTES, 16		| long: GetHandleSize of the PicHandle
	.set R_ROW0, 20			| long: bytes 4 to 7 of row 0 of the image after DrawPicture into the rectangle (0, 32, 16, 48)
	.set R_TELEN, 24		| word: teLength read through the TEHandle after TESetText
	.set R_TETEXT, 28		| long: the first four characters of the text, read through the record's hText
	.set R_TEBYTES, 32		| long: GetHandleSize of hText
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x52454331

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
