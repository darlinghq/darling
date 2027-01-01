| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the portmap1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are those of Inside Macintosh.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _NewCWindow, 0xAA45
	.set _DisposeWindow, 0xA914
	.set _SetPort, 0xA873
	.set _PaintRect, 0xA8A2
	.set _NewHandle, 0xA122
	.set _DisposeHandle, 0xA023
	.set _HLock, 0xA029
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 440

	.set G_RECORD, -64
	.set G_PB, -260
	.set PB_SIZE, 128

| The result record, big-endian, in the file PORTMAP1.result.
	.set R_MAGIC, 0			| 'PMP1'
	.set R_OFFSCREEN, 4		| long: a pixel of the program's map after PaintRect with the map stored in portPixMap
	.set R_OUTSIDE, 8		| long: a pixel the rectangle does not cover
	.set R_DONE, 12			| long: 1 after the map was disposed of, the port's own handle stored again and the port drawn into
	.set R_FIELD, 16		| long: 1 when portPixMap then holds the port's own handle
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x504d5031

	.set ROW_BYTES, 64			| 16 pixels of 32 bits
	.set PIXELS_SIZE, 16 * ROW_BYTES
	.set PIXMAP_SIZE, 50

	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
