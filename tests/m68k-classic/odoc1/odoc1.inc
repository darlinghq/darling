| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the odoc1 fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Pack8, 0xA816
	.set _WaitNextEvent, 0xA860
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Close, 0xA001

| Selectors of _Pack8 (Inside Macintosh: Interapplication Communication, the Apple Event Manager)
	.set SEL_INSTALL_HANDLER, 0x091F
	.set SEL_PROCESS_EVENT, 0x021B
	.set SEL_GET_PARAM_DESC, 0x0812
	.set SEL_COUNT_ITEMS, 0x0407
	.set SEL_GET_NTH_PTR, 0x100A

	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The result record, written big-endian to the file ODOC1.result after every "open documents" event
	.set R_MAGIC, 0			| 'ODC1'
	.set R_EVENTS, 4		| word: how many 'odoc' events the handler had
	.set R_ITEMS, 6		| word: how many documents they named (at most MAX_ITEMS are recorded)
	.set R_ERR, 8			| word: the errors of AEGetParamDesc and AECountItems, or'ed
	.set R_FIRST, 10		| the items
	.set I_GET, 0			| word: AEGetNthPtr as typeFSS
	.set I_OPEN, 2			| word: _HOpen of the file specification
	.set I_TEXT, 4			| 8 bytes read from the file
	.set I_NAME, 12		| 32 bytes: the name, a Pascal string
	.set ITEM_SIZE, 44
	.set MAX_ITEMS, 4
	.set R_OAPP, 186		| word: how many "open application" events the program had
	.set RECORD_SIZE, 188
	.set RECORD_MAGIC, 0x4F444331
| A5 globals
	.set G_RECORD, -192
	.set G_EVENT, -208
	.set G_PB, -336
	.set G_SPEC, -408		| FSSpec: vRefNum, parID, name (70 bytes)
	.set G_LIST, -416		| AEDescList
	.set G_COUNT, -420
	.set G_INDEX, -424
	.set G_KEYWORD, -428
	.set G_TYPE, -432
	.set G_ACTUAL, -436
	.set BELOW_A5, 440
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_DIRID, 48
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
	.set HIGH_LEVEL_EVENT, 23
