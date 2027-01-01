| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the port pixel map fixture portpix1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _OpenCPort, 0xAA00
	.set _CloseCPort, 0xA87D
	.set _PaintRect, 0xA8A2
	.set _CopyBits, 0xA8EC
	.set _SetPortPix, 0xAA06
	.set _NewPtrClear, 0xA31E
	.set _NewHandle, 0xA122

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -440		| the result record, RECORD_SIZE bytes
	.set G_CPORT, -600		| the CGrafPort of OpenCPort, 108 bytes
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The offscreen images: 100 x 50 pixels at 8 bits
	.set OFF_ROWBYTES, 100
	.set OFF_BYTES, 5000
	.set PIXMAP_BYTES, 50
	.set SCREEN_MARK, 42

| The result record, written big-endian to the file PORTPIX1.result.
	.set R_MAGIC, 0			| 'CPT1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_DEPTH, 6			| word: the pixel size of the new port's pixel map
	.set R_A_IN, 8			| byte: the first image inside the painted rectangle
	.set R_A_OUT, 9			| byte: the first image outside it
	.set R_SCR_BEFORE, 10		| byte: the screen at the place of R_A_IN before painting
	.set R_SCR_AFTER, 11		| byte: and after
	.set R_B_IN, 12			| byte: the second image (the program's own pixel map) inside the second rectangle
	.set R_B_OUT, 13		| byte: and outside it
	.set R_A_STILL, 14		| byte: the first image at the place of R_B_IN, which the second rectangle must not reach
	.set R_FIELD, 16		| long: 1 when portPixMap is the handle that SetPortPix was given
	.set R_C_IN, 20			| byte: the third image (the map given to SetPortPix) inside the third rectangle
	.set R_C_OUT, 21		| byte: and outside it
	.set R_COPY_IN, 22		| byte: the second image where CopyBits copied the third rectangle from the port
	.set R_SCR_END, 23		| byte: the screen at the place of R_A_IN after all of it
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x43505431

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
