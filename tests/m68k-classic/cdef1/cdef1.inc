| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the cdef1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
| The ID of the 'CDEF' resource (build.sh CDEF_ID). 128 is in the application's own range of IDs. 8 is the ID of a definition the System
| has as well (procID 128 is the tab control's): the application's own resource comes first, as GetResource finds it before the System's.
	.ifndef CDEF_ID
	.set CDEF_ID, 128
	.endif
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
	.set _InitCursor, 0xA850
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _FrameRect, 0xA8A1
	.set _NewControl, 0xA954
	.set _DisposeControl, 0xA955
	.set _HiliteControl, 0xA95D
	.set _GetControlValue, 0xA960
	.set _SetControlValue, 0xA963
	.set _TestControl, 0xA966
	.set _FindControl, 0xA96C

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -228		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -232		| long: the window
	.set G_CTL, -236		| long: the control
	.set G_FOUND, -240		| long: the control FindControl found
	.set G_COUNTERS, -264		| what the control definition function counts, CNT_SIZE bytes (the control's refCon points here)
	.set G_PB, -392			| an HFS parameter block, 128 bytes
	.set G_WSTORE, -548		| the window's storage, 156 bytes
	.set BELOW_A5, 568
| What the control definition function writes through the control's refCon (cdef.s)
	.set CNT_INIT, 0		| word: initCntl messages
	.set CNT_VARCODE, 2		| word: the variation code of the last message
	.set CNT_DRAW, 4		| word: drawCntl messages
	.set CNT_HILITE, 6		| word: contrlHilite at the last drawCntl
	.set CNT_VALUE, 8		| word: contrlValue at the last drawCntl
	.set CNT_TEST, 10		| word: testCntl messages
	.set CNT_DISPOSE, 12		| word: dispCntl messages
	.set CNT_PORT, 16		| long: thePort at the last drawCntl
	.set CNT_POINT, 20		| long: the parameter of the last testCntl
	.set CNT_SIZE, 24
| The result record, written big-endian to the file CDEF1.result.
	.set R_MAGIC, 0			| 'CDF1'
	.set R_CTL, 4			| long: the control NewControl gave
	.set R_DEREF, 8			| long: the record the control (a handle) points to
	.set R_RECT, 12			| 8 bytes: contrlRect
	.set R_VIS, 20			| byte: contrlVis
	.set R_HILITE, 21		| byte: contrlHilite
	.set R_VALUE, 22		| word: contrlValue
	.set R_MIN, 24			| word: contrlMin
	.set R_MAX, 26			| word: contrlMax
	.set R_REFCON, 28		| long: contrlRfCon
	.set R_TITLE, 32		| 8 bytes: contrlTitle
	.set R_IN, 40			| word: FindControl at a point inside the control
	.set R_OUT, 42			| word: FindControl at a point outside
	.set R_TEST, 44			| word: TestControl at a point inside
	.set R_NEWVALUE, 46		| word: GetControlValue after SetControlValue(8)
	.set R_DATA, 48			| long: contrlData after the definition function stored into it
	.set R_WINDOW, 52		| long: qd.thePort after SetPort(window): the window's port as the application sees it
	.set R_COUNTERS, 56		| CNT_SIZE bytes: what the definition function counted, copied after DisposeControl
	.set R_AFTER_VALUE, 80		| word: contrlValue in the record after SetControlValue (0 where the record is not read)
	.set RECORD_SIZE, 84
	.set RECORD_MAGIC, 0x43444631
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
