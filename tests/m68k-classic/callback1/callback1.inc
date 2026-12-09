| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the callback fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _NewHandle, 0xA122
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
	.set _GetNewDialog, 0xA97C
	.set _DisposeDialog, 0xA983
	.set _ModalDialog, 0xA991
	.set _Alert, 0xA985
	.set _NoteAlert, 0xA987
	.set _GetNewControl, 0xA9BE
	.set _SetControlValue, 0xA963
	.set _GetControlValue, 0xA960
	.set _FindControl, 0xA96C
	.set _TrackControl, 0xA968
	.set _SetControlAction, 0xA96B

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_DLG, -244		| long: the DialogPtr
	.set G_CTL, -248		| long: the ControlHandle
	.set G_ITEM, -250		| word: the item ModalDialog returns
	.set G_CALLS, -252		| word: how many times the filter procedure ran
	.set G_SEEN, -254		| word: bit n is set when the filter procedure saw an event of kind n
	.set G_FOUND, -258		| long: the control FindControl returns
	.set G_PB, -390			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 390
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file CALLBACK1.result.
	.set R_MAGIC, 0			| 'CBK1'
	.set R_ITEM, 4			| word: the item ModalDialog returned (the filter procedure sets 2)
	.set R_CALLS, 6			| word: the filter procedure's calls
	.set R_DLGEQ, 8			| word: 1 when the dialog the filter procedure was given is the one GetNewDialog returned
	.set R_SEEN, 10			| word: the event kinds the filter procedure saw
	.set R_ALERT, 12		| word: Alert's result (its filter procedure sets 1)
	.set R_NOTE, 14			| word: NoteAlert's result (its filter procedure sets 2)
	.set R_CVAL, 16			| word: GetControlValue after SetControlValue(5)
	.set R_FIND, 18			| word: the part FindControl found
	.set R_FOUNDEQ, 20		| word: 1 when FindControl gave the control GetNewControl returned
	.set R_TRACK, 22		| word: TrackControl with no mouse button down (nothing is tracked: 0, or the part under the mouse)
	.set R_WHEN, 24			| word: 1 when the event the filter procedure was given had a time stamp
	.set R_MORE, 26			| word: the filter procedure's last copy of the item number, which ModalDialog gave it (0)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x43424B31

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
