| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Standard File dialog hook fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set _GetDItem, 0xA98D
	.set _HiliteControl, 0xA95D

	.set SEL_SFGETFILE, 2

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set G_QD_THEPORT, -4
	.set G_RECORD, -300		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_SFR, -400		| an SFReply, 74 bytes
	.set G_TYPES, -420		| an SFTypeList, 16 bytes
	.set G_PB, -560			| an HFS parameter block, 128 bytes
	.set G_HOOK, -564		| word: bit 0 set by the hook's first call (-1), bit 1 by its last call (-2), bit 2 by the Open item (1), bit 3 by any other item
	.set G_HITEM, -570		| long: the item handle the hook got from GetDItem
	.set G_HTYPE, -574		| word: its item type
	.set G_HBOX, -582		| the item rectangle, 8 bytes
	.set BELOW_A5, 600

| The result record, written big-endian to the file SF2.result.
	.set R_MAGIC, 0			| 'SFP2'
	.set R_STEP, 4			| word: 1 before the dialog is shown, 2 at the end
	.set R_HOOK, 6			| the hook's calls
	.set R_GOOD, 8			| SFGetFile: good
	.set R_VREF, 10			| vRefNum
	.set R_NAME, 12			| fName, 32 bytes
	.set RECORD_SIZE, 44
	.set RECORD_MAGIC, 0x53465032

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
