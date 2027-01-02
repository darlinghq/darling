| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the port BitMap fixture bitsaddr1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _SetPortBits, 0xA875
	.set _PaintRect, 0xA8A2
	.set _NewPtrClear, 0xA31E

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -440		| the result record, RECORD_SIZE bytes
	.set G_PORT, -600		| the GrafPort of OpenPort, 108 bytes
	.set G_BITS, -620		| a BitMap, 14 bytes
	.set G_SB_BASE, -126		| qd.screenBits: baseAddr, rowBytes, bounds
	.set G_SB_ROWBYTES, -122
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The offscreen image: 480 pixels wide (60 bytes of them in rows of 62) and 100 rows, one bit a pixel
	.set OFF_ROWBYTES, 62
	.set OFF_BYTES, 6200
	.set SCREEN_MARK, 42

| The result record, written big-endian to the file BITSADDR1.result.
	.set R_MAGIC, 0			| 'PBT1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_ROWBYTES, 6		| word: the port's portBits.rowBytes after SetPortBits of a BitMap without a base address
	.set R_BOUNDS, 8		| 2 longs: and its bounds
	.set R_IN, 16			| byte: the image inside the painted rectangle
	.set R_OUT, 17			| byte: and outside it
	.set R_SCR_BEFORE, 18		| byte: the screen before painting
	.set R_SCR_AFTER, 19		| byte: and after
	.set R_SB_ROWBYTES, 20		| word: qd.screenBits.rowBytes
	.set R_BACK_ROWBYTES, 22	| word: the port's portBits.rowBytes after SetPortBits of qd.screenBits
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x50425431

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
