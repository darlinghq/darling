| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the CustomGetFile fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91) and "The Standard
| File Package" (the selector word on top of the stack for _Pack3).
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
	.set _Pack3, 0xA9EA

	.set SEL_CUSTOMGETFILE, 8

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set G_QD_THEPORT, -4
	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_REPLY, -400		| a StandardFileReply, 88 bytes
	.set G_TYPES, -420		| an SFTypeList, 16 bytes
	.set G_PB, -560			| an HFS parameter block, 128 bytes
	.set G_NULLS, -564		| word: null events the hook has seen
	.set BELOW_A5, 600

| StandardFileReply
	.set SFR_GOOD, 0
	.set SFR_FILE, 6		| sfFile: an FSSpec: vRefNum (word), parID (long), name (Str63)
	.set SFR_ISFOLDER, 80
	.set SFR_SIZE, 88

| The result record, written big-endian to the file SF3.result.
	.set R_MAGIC, 0			| 'SFP3'
	.set R_STEP, 4			| word: 1 when the dialog shows (first null event), 2 at the end
	.set R_FVREF, 12		| word: sfFile.vRefNum at the first call of the hook
	.set R_FPARID, 14		| long: sfFile.parID at the first call
	.set R_FLEN, 18			| byte: length of sfFile.name at the first call
	.set R_FISDIR, 19		| byte: sfIsFolder at the first call
	.set R_SLEN, 20			| byte: length of sfFile.name at the last null event
	.set R_SISDIR, 21		| byte: sfIsFolder at the last null event
	.set R_SNAME, 22		| 32 bytes: that name as a Pascal string
	.set R_GOOD, 54			| word: sfGood at the end
	.set RECORD_SIZE, 56
	.set RECORD_MAGIC, 0x53465033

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
