| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the control storage fixture ctlstore1 (our own source, GNU as syntax for m68k-elf). Frames follow Inside Macintosh volume I
| "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _NewPtr, 0xA11E
	.set _GetPtrSize, 0xA021
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _TENew, 0xA9D2
	.set _InitDialogs, 0xA97B
	.set _SetPort, 0xA873
	.set _NewWindow, 0xA913
	.set _CloseWindow, 0xA92D
	.set _DisposWindow, 0xA914
	.set _BeginUpdate, 0xA922
	.set _EndUpdate, 0xA923
	.set _InvalRect, 0xA928
	.set _NewControl, 0xA954
	.set _ShowControl, 0xA957
	.set _FindControl, 0xA96C
	.set _GetNewDialog, 0xA97C
	.set _GetDItem, 0xA98D
	.set _ModalDialog, 0xA991
	.set _DisposDialog, 0xA983
	.set _GetNextEvent, 0xA970

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world
	.set G_QD_THEPORT, -4
	.set G_R, -296			| the record, R_SIZE bytes
	.set G_PB, -424			| an HFS parameter block, 128 bytes
	.set G_RECT, -432		| a Rect
	.set G_EVENT, -448		| an EventRecord
	.set G_CTL1, -452
	.set G_CTL2, -456
	.set G_CALLS, -458		| word: calls of the filter
	.set G_KIND, -460		| word
	.set G_WINDOW, -616		| the storage of a window record (156 bytes)
	.set G_DIALOG, -786		| the storage of a dialog record (170 bytes)
	.set BELOW_A5, 788
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set CONTROL_LIST, 140		| fields of the WindowRecord and the DialogRecord
	.set ITEMS, 156
	.set TEXT_H, 160
	.set CTL_NEXT, 0		| fields of the ControlRecord
	.set CTL_OWNER, 4
	.set CTL_RECT, 8
	.set CTL_VIS, 16
	.set IN_PORT, 82		| of the TERec

| The record, written to CSTO.r1 (see code1.s)
	.set R_MAGIC, 0			| 'CST1'
	.set R_STAGE, 4			| word
	.set R_CTL1_FOUND, 6		| word: controlList is the second control, whose nextControl is the first, whose nextControl is NIL
	.set R_WINDOW, 8		| the storages
	.set R_DIALOG, 12
	.set R_OWNER1, 16		| contrlOwner of the controls
	.set R_OWNER2, 20
	.set R_HIDDEN, 24		| word: FindControl's part for a control whose contrlVis the application cleared
	.set R_PART, 26			| word: and once it is shown, at the contrlRect that the application wrote
	.set R_INPORT, 28		| inPort of an edit record
	.set R_DLGPORT, 32		| inPort of the dialog's
	.set R_ITEMH, 36		| the first handle in the item list
	.set R_CTLH, 40			| the handle that GetDItem gives for the item
	.set R_DLGLIST, 44		| controlList of the dialog
	.set R_DLGOWNER, 48		| contrlOwner of the control
	.set R_HIT, 52			| word: ModalDialog's item
	.set R_UPDATES, 54		| word: the update events that the filter got, and the messages of the first four
	.set R_UPDATED, 56
	.set R_EVENT, 72		| word: the event after the dialog, and its message
	.set R_MESSAGE, 74
	.set R_CLOSED, 78		| the size of a block from NewPtr after CloseWindow of the window in it
	.set R_DISPOSED, 82		| and after DisposWindow
	.set R_SIZE, 86

	.set RECORD_MAGIC, 0x43535431
	.set UPDATE_EVT, 6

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
