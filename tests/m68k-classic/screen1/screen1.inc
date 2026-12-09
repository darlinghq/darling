| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the 1-bit screen fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _NewHandle, 0xA122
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
	.set _SetPortBits, 0xA875
	.set _FillRect, 0xA8A5
	.set _CopyBits, 0xA8EC
	.set _TETextBox, 0xA9CE
	.set _GetPattern, 0xA9B8
	.set _SetFontLock, 0xA903
	.set _WaitNextEvent, 0xA860

	.ifndef HOLD_PASSES
	.set HOLD_PASSES, 0
	.endif

	.set LM_ScrnBase, 0x824
	.set LM_ScreenRow, 0x106

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5); qd.screenBits is at -126(A5) (Imaging With QuickDraw, Table 2-1).
	.set G_QD_THEPORT, -4
	.set G_QD_BLACK, -20
	.set G_QD_SCREENBITS, -126
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_EVENT, -192		| an EventRecord, 16 bytes
	.set G_PB, -320			| an HFS parameter block, 128 bytes
	.set G_PORT, -432		| a GrafPort, 108 bytes
	.set G_BITS, -448		| a BitMap, 14 bytes
	.set G_BUF, -704		| the application's own 1-bit image: 64 pixels (8 bytes) a row, 32 rows
	.set BELOW_A5, 704
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set BUF_ROWBYTES, 8
	.set BUF_ROWS, 32

| The result record, written big-endian to the file SCRN1.result.
	.set R_MAGIC, 0			| 'SCR1'
	.set R_FLAGS, 4			| word: bit 0 screenBits.baseAddr set, 1 ScrnBase equals it, 2 ScreenRow equals rowBytes, 3 read back the direct write
	.set R_ROWBYTES, 6		| word: screenBits.rowBytes
	.set R_BOTTOM, 8		| word: screenBits.bounds.bottom
	.set R_RIGHT, 10		| word: screenBits.bounds.right
	.set R_BUF0, 12			| long: the first four bytes of the first row of the own image after FillRect through SetPortBits
	.set R_BUF20, 16		| long: the first four bytes of row 20
	.set R_COPY_IN, 20		| long: the four bytes at the screen where CopyBits put the black rows
	.set R_COPY_OUT, 24		| long: the four bytes where it put the white rows
	.set R_TEXT, 28			| long: the number of nonzero bytes TextBox left in the right half of the image's lower rows
	.set R_PAT, 32			| long: the first four bytes of GetPattern(128)
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x53435231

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
