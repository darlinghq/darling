| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the dlgrec1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4

	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewPtrClear, 0xA31E
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _PtrToHand, 0xA9E3
	.set _UpdtDialog, 0xA978
	.set _DrawDialog, 0xA981
	.set _GetDItem, 0xA98D
	.set _GetPixel, 0xA865
	.set _SetPtrSize, 0xA020
	.set _CloseWindow, 0xA92D
	.set _GetResource, 0xA9A0
	.set _NewControl, 0xA954
	.set _FindDItem, 0xA984
	.set _SetIText, 0xA98F
	.set _SelIText, 0xA97E
	.set _HideDItem, 0xA827
	.set _ShowDItem, 0xA828
	.set _SetDItem, 0xA98E
	.set _HLock, 0xA029
	.set _HNoPurge, 0xA04A
	.set _HSetRBit, 0xA067
	.set _TENew, 0xA9D2
	.set _TESetText, 0xA9CF
	.set _TESetSelect, 0xA9D1
	.set _GetHandleSize, 0xA025
	.set _DialogSelect, 0xA980
	.set _IsDialogEvent, 0xA97F
	.set _GetPtrSize, 0xA021

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -256		| the result record (below the QuickDraw globals)
	.set G_PB, -384
	.set G_RECT, -392
	.set G_HANDLE, -396
	.set G_TYPE, -398
	.set G_CALLS, -404
	.set G_LABEL, -408
	.set G_EDIT, -412
	.set G_EVENT, -436		| an EventRecord
	.set G_HIT, -438
	.set G_DIALOG, -444
	.set G_CONTROL, -448		| the button the program makes
	.set G_CLOSE, -450		| not 0: the user item procedure closes its window
	.set G_QD, -660			| the QuickDraw globals: thePort at G_QD + 202
	.set BELOW_A5, 660
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian longs, in the file DLGREC1.result.
	.set R_MAGIC, 0
	.set R_OWN, 4
	.set R_LABEL, 8
	.set R_EDIT, 12
	.set R_CALLS, 16
	.set R_USERITEM, 20
	.set R_USERWIN, 24
	.set R_GOT1, 28
	.set R_GOT3, 32
	.set R_BADCOUNT, 36
	.set R_SHORT, 40
	.set R_DONE, 44
	.set R_OTHERKIND, 48
	.set R_TYPED, 52
	.set R_LENGTH, 56
	.set R_FIELD, 60
	.set R_CLICKED, 64
	.set R_PTRSIZE, 68
	.set R_AFTER, 72
	.set R_CTRL, 76
	.set R_FOUND, 80
	.set R_GONE, 84
	.set R_SELFIELD, 88
	.set R_SELLENGTH, 92
	.set R_HIDDEN, 96
	.set R_SHOWN, 100
	.set R_SETRECT, 104
	.set R_SETPROC, 108
	.set R_SETKIND, 112
	.set R_ISDIALOG, 116
	.set R_OWNKIND, 120
	.set R_PLAIN, 124
	.set RECORD_SIZE, 128
	.set RECORD_MAGIC, 0x444C5231		| 'DLR1'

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
