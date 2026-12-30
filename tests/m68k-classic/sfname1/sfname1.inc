| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the sfname1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT);
| frames follow Inside Macintosh volume I "Using Assembly Language" and "The Standard File Package" (the selector word on top of the stack for _Pack3).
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
	.set _SetPort, 0xA873
	.set _GetDialogItem, 0xA98D
	.set _LocalToGlobal, 0xA870
	.set _GetPixel, 0xA865
	.set _TickCount, 0xA975
	.set _HFSDispatch, 0xA260

	.set SEL_SFPGETFILE, 4
	.set ITEM_LIST, 7		| the file list of SFGetFile's dialog
	.set ITEM_DIR, 4		| its directory popup
	.set ITEM_CANCEL, 3

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -400
	.set G_SFR, -500		| an SFReply, 74 bytes
	.set G_TYPES, -520		| an SFTypeList, 16 bytes
	.set G_PB, -660
	.set G_STATE, -662		| word: the null events the filter has seen
	.set G_WHEN, -666		| long: the time of the first click
	.set G_TYPE, -668		| word
	.set G_H, -672			| long
	.set G_BOX, -680		| rect, 8 bytes
	.set G_PT, -684			| point
	.set G_START, -688		| long: the time the dialog was started
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file SFNAME1.result.
	.set R_MAGIC, 0			| 'SFN1'
	.set R_STATE, 4			| word: how many null events the filter saw (the dialog ended)
	.set R_GOOD, 6			| word: reply.good (0, cancelled)
	.set R_INSIDE, 8		| word: black pixels inside the box of the name
	.set R_OUTSIDE, 10		| word: black pixels to the right of it
	.set RECORD_SIZE, 12
	.set RECORD_MAGIC, 0x53464E31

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
