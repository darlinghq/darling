| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dcmp1 fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _GetResource, 0xA9A0
	.set _SizeRsrc, 0xA9A5
	.set _MaxSizeRsrc, 0xA821
	.set _ResError, 0xA9AF

| Two jump table entries: main (segment 1) and the routine of segment 2, which is stored compressed
	.set JT_OFFSET, 32
	.set JT_LENGTH, 16
	.set G_RECORD, -64
	.set G_PB, -200
	.set BELOW_A5, 208
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file DCMP1.result
	.set R_MAGIC, 0			| 'DCM1'
	.set R_SEG, 4			| long: what the routine of the compressed CODE 2 returns
	.set R_DATA, 8			| long: the first long of 'TEST' 128, compressed with a header of type 8
	.set R_SIZE, 12			| long: SizeRsrc of it
	.set R_MAX, 16			| long: MaxSizeRsrc of it
	.set R_DATA9, 20		| long: the first long of 'TEST' 129, type 9
	.set R_ERR, 24			| word: ResError after it
	.set R_MISSING, 26		| word: ResError for 'TEST' 130, whose 'dcmp' is in no file (-186)
	.set R_MISSINGH, 28		| word: 1 if that gave a handle
	.set R_BAD, 30			| word: ResError for 'TEST' 131, whose header type is unknown (-185)
	.set R_BADH, 32			| word: 1 if that gave a handle
	.set R_LENGTH, 34		| word: ResError for 'TEST' 132, whose header gives more than a resource can hold (-185)
	.set R_SELF, 36			| word: ResError for 'TEST' 133, whose 'dcmp' is stored compressed by itself (-186)
	.set R_PART, 40			| long: four bytes of 'TEST' 128 from offset 4, read with ReadPartialResource
	.set _ResourceDispatch, 0xA822
	.set R_STRESS, 44		| long: how many of the STRESS_COUNT compressed resources loaded under a VBL task were right
	.set RECORD_SIZE, 48
	.set STRESS_FIRST, 1000
	.set STRESS_COUNT, 400
	.set _ReleaseResource, 0xA9A3
	.set _TickCount, 0xA975
	.set _VInstall, 0xA033
	.set _VRemove, 0xA034
	.set CURMAP, 0xA5A
	.set G_VBL, -16			| the VBL task record, 14 bytes
	.set RECORD_MAGIC, 0x44434D31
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
