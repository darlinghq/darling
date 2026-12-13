| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the asyncfm1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91); parameter block offsets follow Inside
| Macintosh: Files (the HFS records share a 24-byte header: ioCompletion 12, ioResult 16, ioNamePtr 18, ioVRefNum 22).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Open, 0xA000
	.set _Close, 0xA001
	.set _Write, 0xA003
	.set _Create, 0xA008
	.set _Delete, 0xA009
	.set _GetFInfo, 0xA00C
	.set _SetEOF, 0xA012
	.set _MountVol, 0xA00F
	.set _OffLine, 0xA035
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _HRenameAsync, 0xA60B
	.set _HGetVInfoAsync, 0xA607
	.set _GetVolAsync, 0xA414
	.set _SetVolAsync, 0xA415
	.set _SetFLockAsync, 0xA441
	.set _RstFLockAsync, 0xA442
	.set _HFSDispatch, 0xA260
	.set _HFSDispatchAsync, 0xA660
	.set _FSDispatchAsync, 0xA460
	.set _HighLevelFSDispatch, 0xAA52
	.set CurrentA5, 0x904

| HFSDispatch selectors (Inside Macintosh: Files)
	.set SEL_OPENWD, 1
	.set SEL_CLOSEWD, 2
	.set SEL_CATMOVE, 5
	.set SEL_DIRCREATE, 6
	.set SEL_GETWDINFO, 7
	.set SEL_GETFCBINFO, 8
	.set SEL_LOCKRANGE, 0x10
	.set SEL_UNLOCKRANGE, 0x11
	.set SEL_EXCHANGEFILES, 0x17
	.set SEL_OPENDF, 0x1A
	.set SEL_GETVOLPARMS, 0x30
	.set SEL_GETDIRACCESS, 0x32
	.set SEL_MAPID, 0x34
	.set SEL_MAPNAME, 0x35
	.set SEL_OPENDENY, 0x38
| HighLevelFSDispatch selectors
	.set SEL_FSMAKESPEC, 1
	.set SEL_FSPSETFLOCK, 9
	.set SEL_FSPRSTFLOCK, 10
	.set SEL_FSPCATMOVE, 12
	.set SEL_FSPEXCHANGE, 15

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The A5 world. Below A5: the QuickDraw globals (130 bytes), then the application's.
	.set G_RECORD, -360		| the result record, RECORD_SIZE bytes
	.set G_PB, -488			| a parameter block, 128 bytes
	.set G_IDX, -490		| word: byte index of the next value in the record
	.set G_VREF, -492		| word: the default directory's reference number (PBGetVol)
	.set G_WD, -494			| word: the working directory of the folder
	.set G_REF, -496		| word: an open file's reference number
	.set G_DIR, -500		| long: the directory ID of the folder
	.set G_SPEC1, -580		| FSSpec, 70 bytes (aligned to 80)
	.set G_SPEC2, -660
	.set G_BUF, -740		| 64 bytes: a buffer for the volume parameters
	.set G_NAMEBUF, -820		| 64 bytes: a Pascal string buffer
	.set BELOW_A5, 824
| The result record, written big-endian to the file ASYNCFM1.result: a header and R_VALS, an array of words that check_result.py lists.
	.set R_MAGIC, 0			| 'AFM1'
	.set R_CALLS, 4			| word: how many times the completion routine ran
	.set R_LASTD0, 6		| word: D0 as the completion routine saw it, the last time
	.set R_BADA0, 8			| word: completion calls whose A0 was not the parameter block that was passed
	.set R_BADRES, 10		| word: completion calls where ioResult was not equal to D0
	.set R_PBADDR, 12		| long: the address of the parameter block of the last asynchronous call
	.set R_VALS, 16
	.set RECORD_SIZE, 216
	.set RECORD_MAGIC, 0x41464D31
	.set PB_SIZE, 128
	.set IO_COMPLETION, 12
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_DENYMODES, 26
	.set IO_PERMSSN, 27
	.set IO_MISC, 28
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_ACTCOUNT, 40
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_DIRID, 48
	.set IO_FLLGLEN, 54
	.set IO_VOLINDEX, 28
	.set IO_VDRVINFO, 72
	.set IO_NEWNAME, 28
	.set IO_NEWDIRID, 36
	.set IO_DESTNAMEPTR, 28
	.set IO_OBJTYPE, 26
	.set IO_OBJNAMEPTR, 28
	.set IO_OBJID, 32
	.set IO_FCBINDX, 28
	.set IO_FCBPARID, 58
	.set IO_WDPROCID, 28
	.set IO_WDVREFNUM, 32
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
