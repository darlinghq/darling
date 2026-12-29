| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the macbin1 fixture (our own source, GNU as syntax for m68k-elf); frames follow Inside Macintosh volume I "Using Assembly
| Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _HOpenRF, 0xA20A
	.set _HGetFileInfo, 0xA20C
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _Get1Resource, 0xA81F
	.set _AddResource, 0xA9AB
	.set _UpdateResFile, 0xA999
	.set _NewHandle, 0xA122
	.set _ResError, 0xA9AF
	.set _CurResFile, 0xA994
	.set CurApName, 0x910

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| Below A5: the result record, a parameter block, a buffer
	.set G_RECORD, -256
	.set G_PB, -392
	.set BELOW_A5, 400
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file MACBIN1.result
	.set R_MAGIC, 0			| 'MBN1'
	.set R_INFO, 4			| word: PBHGetFInfo of the program's own file
	.set R_TYPE, 6			| long: its type
	.set R_CREATOR, 10		| long: its creator
	.set R_DLEN, 14			| long: the length of its data fork
	.set R_RLEN, 18			| long: the length of its resource fork
	.set R_DERR, 22			| word: open and read 4 bytes of the data fork at offset 4
	.set R_DATA, 24			| 4 bytes
	.set R_RERR, 28			| word: the same of the resource fork at offset 0
	.set R_RDATA, 30		| 4 bytes (the offset of the resource data: 0x100)
	.set R_BERR, 34			| word: open and read 4 bytes of the file "beside"
	.set R_BDATA, 36		| 4 bytes
	.set R_HAD, 40			| word: 1 if the program's resource file had 'STR ' 200 at the start, else 0
	.set R_AERR, 42			| word: ResError of AddResource and UpdateResFile, when it was not there
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x4D424E31
	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_FLFNDRINFO, 32
	.set IO_FLLGLEN, 54
	.set IO_FLRLGLEN, 64
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
