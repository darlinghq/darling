| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the old-style File Manager fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Open, 0xA000
	.set _Close, 0xA001
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _GetVInfo, 0xA007
	.set _Create, 0xA008
	.set _Delete, 0xA009
	.set _Rename, 0xA00B
	.set _GetFInfo, 0xA00C
	.set _SetFInfo, 0xA00D
	.set _GetEOF, 0xA011
	.set _SetEOF, 0xA012
	.set _FlushVol, 0xA013
	.set _GetVol, 0xA014
	.set _SetVol, 0xA015
	.set _Eject, 0xA017
	.set _GetFPos, 0xA018
	.set _SetFPos, 0xA044
	.set _HFSDispatch, 0xA260
	.set SEL_OPENWD, 1
	.set SEL_CLOSEWD, 2
	.set SEL_DIRCREATE, 6
	.set SEL_GETWDINFO, 7

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world.
	.set G_RECORD, -320		| the result record, RECORD_SIZE bytes
	.set G_PB, -448			| a parameter block, 128 bytes
	.set G_BUF, -480		| a buffer, 32 bytes
	.set G_SAVEVREF, -484		| the volume reference number GetVol answered first
	.set BELOW_A5, 484
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file FIL1.result: a magic, two blocks for the file cycle (in the default directory and
| through a working directory) and the working directory results.
	.set R_MAGIC, 0			| 'FIL1'
	.set R_SCOPE0, 4		| the file cycle by name in the default directory
	.set R_SCOPE1, 104		| the same through the reference number of a working directory
	.set R_EXTRA, 204
	.set RECORD_SIZE, 280
	.set RECORD_MAGIC, 0x46494C31
| Offsets in a file cycle block (longs): the results of Create, Create again, Open, Write and its count, SetEOF, GetEOF and its value,
| SetFPos, Read, its count and the two bytes read, GetFPos and its value, Close, SetFInfo, GetFInfo, the type, creator, logical length and
| file number of that, Rename, GetFInfo of the old name and of the new one, and Delete
	.set S_CREATE, 0
	.set S_DUP, 4
	.set S_OPEN, 8
	.set S_WRITE, 12
	.set S_WRCOUNT, 16
	.set S_SETEOF, 20
	.set S_GETEOF, 24
	.set S_EOF, 28
	.set S_SETFPOS, 32
	.set S_READ, 36
	.set S_RDCOUNT, 40
	.set S_RDDATA, 44
	.set S_GETFPOS, 48
	.set S_POS, 52
	.set S_CLOSE, 56
	.set S_SETFINFO, 60
	.set S_GETFINFO, 64
	.set S_TYPE, 68
	.set S_CREATOR, 72
	.set S_LGLEN, 76
	.set S_FLNUM, 80
	.set S_RENAME, 84
	.set S_OLDNAME, 88
	.set S_NEWNAME, 92
	.set S_DELETE, 96
| Offsets in the extra block
	.set X_DIRCREATE, 0
	.set X_DIRID, 4
	.set X_OPENWD, 8
	.set X_WDREF, 12
	.set X_GETWDINFO, 16
	.set X_INFODIR, 20
	.set X_INFOVOL, 24
	.set X_INFOPROC, 28
	.set X_GETVINFO, 32
	.set X_FLUSHVOL, 36
	.set X_GETVOL, 40
	.set X_VREF, 44
	.set X_SETVOL, 48
	.set X_CREATE_DEFAULT, 52
	.set X_SETVOL_BACK, 56
	.set X_EJECT, 60
	.set X_CLOSEWD, 64
	.set X_CREATE_CLOSED, 68
	.set X_VREF_AFTER, 72

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_MISC, 28
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_ACTCOUNT, 40
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_WDINDEX, 26
	.set IO_WDPROCID, 28
	.set IO_WDVREFNUM, 32
	.set IO_DIRID, 48		| ioDirID, ioWDDirID (the file number in the old records)
	.set FI_TYPE, 32
	.set FI_CREATOR, 36
	.set FI_LGLEN, 54
	.set FS_RDWR_PERM, 3
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
