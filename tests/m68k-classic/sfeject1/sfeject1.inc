| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Standard File eject fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _HGetVInfo, 0xA207
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _Pack3, 0xA9EA
	.set _GetDItem, 0xA98D
	.set _GetPixel, 0xA865
	.set _SetPort, 0xA873

	.set SEL_SFGETFILE, 2
	.set HOOK_NULL, 100
	.set ITEM_CANCEL, 3
	.set ITEM_EJECT, 5
	.set ITEM_DRIVE, 6
	.set ITEM_SCROLL, 8
	.set CONTRL_HILITE, 17		| of a control record

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -400		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_SFR, -500		| an SFReply, 74 bytes
	.set G_TYPES, -520		| an SFTypeList, 16 bytes
	.set G_PB, -660			| an HFS parameter block, 128 bytes
	.set G_PHASE, -662		| word: how many null events the hook has acted on
	.set G_KIND, -664		| word: the type of a dialog item
	.set G_HANDLE, -668		| long: its handle
	.set G_BOX, -676		| its rectangle
	.set BELOW_A5, 700
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SFEJECT1.result.
	.set R_MAGIC, 0			| 'SFE1'
	.set R_STEP, 4			| word: 1 before the dialog, 2 at the end
	.set R_PHASES, 6		| word: the phases the hook went through
	.set R_EJECT_START, 8		| word: contrlHilite of Eject with the startup volume shown
	.set R_EJECT_FLOPPY, 10		| word: with the floppy disk's volume shown
	.set R_EJECT_AFTER, 12		| word: after Eject
	.set R_DRIVE_BEFORE, 14		| word: PBHGetVInfo of drive 1 before Eject
	.set R_DRIVE_AFTER, 16		| word: and after it
	.set R_DARK, 18			| word: the dark pixels sampled inside the scroll bar
	.set R_SAMPLES, 20		| word: of that many
	.set RECORD_SIZE, 24
	.set RECORD_MAGIC, 0x53464531

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
