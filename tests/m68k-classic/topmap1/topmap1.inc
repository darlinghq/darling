| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the topmap1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91) and the parameter blocks Inside Macintosh: Files.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _GetEOF, 0xA011
	.set _SetFPos, 0xA044
	.set _GetResource, 0xA9A0
	.set _StripAddress, 0xA055
	.set _CreateResFile, 0xA9B1
	.set _OpenResFile, 0xA997
	.set _CloseResFile, 0xA99A
	.set _UseResFile, 0xA998
	.set _DisposeHandle, 0xA023
	.set _OpenRFPerm, 0xA9C4
	.set _HOpenResFile, 0xA81A
	.set _HighLevelHFSDispatch, 0xAA52
	.set LM_CUR_MAP, 0xA5A
	.set G_SPEC, -380		| an FSSpec, 70 bytes
	.set LM_CUR_AP_REF_NUM, 0x900
	.set LM_TOP_MAP_HNDL, 0xA50

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: room for the QuickDraw globals (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_RECORD, -304		| the result record, RECORD_SIZE bytes
	.set G_MAP, -308		| long: the address of the map's block
	.set G_PB, -508			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 516
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file TOPMAP1.result.
	.set R_MAGIC, 0			| TMP1
	.set R_CURAP, 4			| word: CurApRefNum
	.set R_MAPREF, 6		| word: the file reference number in the map TopMapHndl leads to (offset 20 of the map)
	.set R_TOPMAP, 8		| long: TopMapHndl
	.set R_READ_ERR, 12		| word: _Read of the first 16 bytes of the file through CurApRefNum
	.set R_EOF_ERR, 14		| word: _GetEOF of CurApRefNum
	.set R_READ_COUNT, 16		| long: ioActCount of that _Read
	.set R_EOF, 20			| long: the logical end of file
	.set R_FILEHEAD, 24		| 16 bytes: the resource header as _Read gave it
	.set R_MAPHEAD, 40		| 16 bytes: the first 16 bytes of the map in memory (the copy of the resource header)
	.set R_SETFPOS_ERR, 56		| word: _SetFPos to the map's attributes in the file
	.set R_READ2_ERR, 58		| word: _Read of 6 bytes at the mark
	.set R_FILEFIELDS, 60		| 6 bytes: the map's attributes, type list offset and name list offset as the file has them
	.set R_MAPFIELDS, 66		| 6 bytes: the same fields of the map in memory
	.set R_D2, 72			| long: D2 after _GetResource, which the program set to 'CODE' before the call
| The chain of maps: after each step the reference numbers from TopMapHndl down, six words, 0 after the last
	.set R_OPENED, 76		| with four more files open, one by each of OpenResFile, HOpenResFile, OpenRFPerm and FSpOpenResFile
	.set R_MIDDLE, 88		| after _CloseResFile of the second of them
	.set R_TOP, 100			| after _CloseResFile of the last
	.set R_USED, 112		| after _UseResFile of the first
	.set R_CLOSED, 124		| after closing the other two
	.set R_CURMAP, 136		| word: CurMap after that _UseResFile
	.set R_REFS, 138		| the four reference numbers, in the order opened
	.set R_SURVIVED, 148		| long: 1 once the program has cut and damaged the chain, disposed of a map, and closed those files
	.set RECORD_SIZE, 152
	.set RECORD_MAGIC, 0x544D5031
	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_MISC, 28
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_ACTCOUNT, 40
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_AT_MARK, 0
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
