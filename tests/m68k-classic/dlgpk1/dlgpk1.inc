| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dlgpk1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT);
| frames follow Inside Macintosh volume I "Using Assembly Language" and "The Standard File Package" (the selector word on top of the stack for _Pack3).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _GetNewDialog, 0xA97C
	.set _DisposDialog, 0xA983
	.set _GetDialogItem, 0xA98D
	.set _Pack3, 0xA9EA
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Read, 0xA002
	.set _Close, 0xA001
	.set _ReallocateHandle, 0xA027
	.set _GetOSTrapAddress, 0xA346
	.set _SetOSTrapAddress, 0xA247

	.set SEL_CUSTOMGETFILE, 8

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 700

	.set G_QD_THEPORT, -4
	.set G_RECORD, -300		| the result record (below the 206 bytes of QuickDraw globals under A5)
	.set G_REPLY, -400		| a StandardFileReply, 88 bytes
	.set G_OLD, -404		| long: the routine that was in the $A0FC vector
	.set G_TYPE, -406		| word: an item type
	.set G_ITEM, -410		| long: an item handle
	.set G_BOX, -418		| an item rectangle
	.set G_PB, -560
	.set G_NULLS, -562		| word: null events the hook saw

	.set PB_SIZE, 128
	.set FRAME, -(PB_SIZE + 8)
| The result record, big-endian, in the file DLGPK1.result.
	.set R_MAGIC, 0			| 'DLP1'
	.set R_DIALOG, 4		| long: the DialogPtr GetNewDialog gave for the packed 'DLOG' (not NIL)
	.set R_TYPE9, 8			| word: the type of item 9 of that dialog (a picture item, 64)
	.set R_HOOKS, 10		| word: how many resources the routine in the vector unpacked (at least the DLOG, the DITL and the CNTL of GetNewDialog)
	.set R_CTYPE9, 12		| word: the type of item 9 of the dialog of CustomGetFile at its first hook call (the same dialog: 64)
	.set R_GOOD, 14			| word: sfGood after the user cancelled
	.set RECORD_SIZE, 16
	.set RECORD_MAGIC, 0x444C5031
	.set RES_ID, 300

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
