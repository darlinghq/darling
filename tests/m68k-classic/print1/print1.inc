| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Printing Manager fixture (our own source, GNU as syntax for m68k-elf). The trap words and the _PrGlue selectors are the
| generated ones of tools/classic-gen (Multiversal PrintMgr.yaml, MIT); frames follow Inside Macintosh volume I "Using Assembly Language".
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _NewHandleClear, 0xA322
	.set _GetTrapAddress, 0xA146
	.set _PrGlue, 0xA8FD
	.set _Unimplemented, 0xA89F
	.set _FrameRect, 0xA8A1
	.set _PaintRect, 0xA8A2
	.set _MoveTo, 0xA893
	.set _LineTo, 0xA891
	.set _CopyBits, 0xA8EC

	.set SEL_PrOpen, 0xC8000000
	.set SEL_PrClose, 0xD0000000
	.set SEL_PrError, 0xBA000000
	.set SEL_PrSetError, 0xC0000200
	.set SEL_PrintDefault, 0x20040480
	.set SEL_PrValidate, 0x52040498
	.set SEL_PrOpenDoc, 0x04000C00
	.set SEL_PrOpenPage, 0x10000808
	.set SEL_PrClosePage, 0x1800040C
	.set SEL_PrCloseDoc, 0x08000484

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world.
	.set G_RECORD, -256		| the result record, RECORD_SIZE bytes
	.set G_PB, -384			| an HFS parameter block, 128 bytes
	.set G_HPRINT, -388		| the THPrint
	.set G_PORT, -392		| the printing port
	.set G_BITMAP, -406		| a BitMap, 14 bytes
	.set G_PIXELS, -1590		| the pixels of the BitMap: 16 rows of 74 bytes
	.set BELOW_A5, 1590
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file PRT1.result.
	.set R_MAGIC, 0			| 'PRT1'
	.set R_TRAP, 4			| word: 1 when _PrGlue is a trap of the system (its address is not _Unimplemented's)
	.set R_ERR_OPEN, 6		| word: PrError after PrOpen
	.set R_ERR_DEFAULT, 8		| word: PrError after PrintDefault
	.set R_VALID, 10		| word: PrValidate of the default record (a Boolean: the high byte)
	.set R_ERR_VALID, 12
	.set R_ERR_OPENDOC, 14
	.set R_PORT, 16			| word: 1 when PrOpenDoc returned a port
	.set R_ERR_OPENPAGE, 18
	.set R_ERR_CLOSEPAGE, 20
	.set R_ERR_CLOSEDOC, 22
	.set R_ERR_CLOSE, 24
	.set R_ERR_NODOC, 26		| word: PrError after a PrOpenPage with no document open (not noErr)
	.set R_ERR_SET, 28		| word: PrError after PrSetError(-5)
	.set R_VALID2, 30		| word: PrValidate of a record with no copies (TRUE)
	.set R_COPIES2, 32		| word: iCopies after it
	.set R_RECORD, 34		| the 120 bytes of the TPrint after PrintDefault
	.set RECORD_SIZE, 154
	.set RECORD_MAGIC, 0x50525431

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

	.set TP_JOB_FILENAME, 74	| prJob.pFileName in the TPrint
