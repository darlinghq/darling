| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Standard File fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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

	.set SEL_SFPUTFILE, 1
	.set SEL_SFGETFILE, 2
	.set SEL_STDPUT, 5
	.set SEL_STDGET, 6

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -400		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_SFR, -500		| an SFReply (74 bytes) or a StandardFileReply (88)
	.set G_TYPES, -520		| an SFTypeList, 16 bytes
	.set G_PB, -660			| an HFS parameter block, 128 bytes
	.set G_HOOK, -662		| word: 1 once the hook has seen the item of the character f
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SFTYPE1.result.
	.set R_MAGIC, 0			| 'SFK1'
	.set R_STEP, 4			| word: the dialog the application is about to show (1 to 5), 6 at the end
	.set R_GOOD1, 6			| dialog 1: good
	.set R_NAME1, 8			| fName, a Pascal string in 32 bytes
	.set R_GOOD2, 40
	.set R_NAME2, 42
	.set R_GOOD3, 74
	.set R_NAME3, 76
	.set R_GOOD4, 108
	.set R_NAME4, 110
	.set R_HOOK, 142		| word: 1 once the hook of dialog 2 has seen the item of the character f
	.set R_GOOD5, 144
	.set R_NAME5, 146
	.set RECORD_SIZE, 180
	.set RECORD_MAGIC, 0x53464B31
	.set HOOK_CHAR_F, 0x1066	| sfHookCharOffset (0x1000) plus 'f'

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
