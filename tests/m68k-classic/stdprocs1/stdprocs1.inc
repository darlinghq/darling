| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the bottleneck procedures fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _GetTrapAddress, 0xA146
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewWindow, 0xA913
	.set _DisposeWindow, 0xA914
	.set _SetPort, 0xA873
	.set _MoveTo, 0xA893
	.set _LineTo, 0xA891
	.set _DrawString, 0xA884
	.set _FrameRect, 0xA8A1
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _SetStdProcs, 0xA8EA
	.set _StdText, 0xA882
	.set _StdLine, 0xA890
	.set _StdRect, 0xA8A0
	.set _GetNewDialog, 0xA97C
	.set _DisposeDialog, 0xA983
	.set _DrawDialog, 0xA981
	.set _UpdateDialog, 0xA978
	.set _SetDialogItem, 0xA98E
	.set _GetNewControl, 0xA9BE
	.set _GetControlAction, 0xA96A
	.set _SetControlAction, 0xA96B

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -304		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_WIN, -308		| long: the WindowPtr
	.set G_DLG, -312		| long: the DialogPtr
	.set G_CTL, -316		| long: the ControlHandle
	.set G_STDRECT, -320		| long: the address SetStdProcs gave rectProc (the standard procedure)
	.set G_RECTCALLS, -322		| word
	.set G_TEXTCALLS, -324		| word
	.set G_LINECALLS, -326		| word
	.set G_VERBS, -328		| word: bit n is set when the rectangle procedure saw the verb n
	.set G_LASTVERB, -330		| word
	.set G_LASTCOUNT, -332		| word: byteCount of the last text call
	.set G_LASTCHAR, -334		| word: the first character of the last text call
	.set G_USERCALLS, -336		| word
	.set G_USERITEM, -338		| word
	.set G_USERDLG, -342		| long
	.set G_LASTRECT, -350		| the rectangle of the last rectangle call, 8 bytes
	.set G_PROCS, -432		| the QDProcs record: 13 procedures of 4 bytes, and room for the opcode procedure of a CQDProcs
	.set G_PB, -560			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 560
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set P_TEXT, 0
	.set P_LINE, 4
	.set P_RECT, 8
	.set PROCS_SIZE, 80

| The result record, written big-endian to the file STDPROCS1.result.
	.set R_MAGIC, 0			| 'SPR1'
	.set R_RECTCALLS, 4		| word: calls of the rectangle procedure (FrameRect, PaintRect, EraseRect: 3)
	.set R_VERBS, 6			| word: the verbs it saw, one bit each (frame 0, paint 1, erase 2: 7)
	.set R_LASTTOP, 8		| word: the rectangle it was given: top
	.set R_LASTLEFT, 10		| word: left
	.set R_TEXTCALLS, 12		| word: calls of the text procedure (DrawString of "AB": 1)
	.set R_COUNT, 14		| word: its byteCount (2)
	.set R_CHAR, 16			| word: the first character it was given ('A')
	.set R_PENTEXT, 18		| word: pnLoc.h after the string, which the standard text procedure moved
	.set R_PENLINE, 20		| long: pnLoc after LineTo(40, 30), which the standard line procedure moved
	.set R_LINECALLS, 24		| word
	.set R_STDEQ, 26		| word: 1 when SetStdProcs gave rectProc the address GetTrapAddress gives the StdRect trap
	.set R_ROUND, 28		| word: 1 when the port's grafProcs reads back as the record the application stored
	.set R_AFTER, 30		| word: the text procedure's calls after grafProcs was set to NIL (still 1)
	.set R_USERCALLS, 32		| word: calls of the user item procedure by DrawDialog and UpdateDialog
	.set R_USERITEM, 34		| word: the item number it was given (1)
	.set R_USERDLGEQ, 36		| word: 1 when the dialog it was given is the one GetNewDialog returned
	.set R_GCA, 38			| word: 1 when GetControlAction returned the action procedure SetControlAction was given
	.set R_GCANIL, 40		| word: 1 when it returned NIL after SetControlAction(NIL)
	.set R_GCAM1, 42		| word: 1 when it returned -1 after SetControlAction(-1)
	.set R_PENAFTER, 44		| word: pnLoc.h after a string drawn with grafProcs NIL (the standard text procedure)
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x53505231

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
