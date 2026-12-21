| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| The 'LDEF' resource 128 of the lnew2 fixture: a list definition function (Inside Macintosh: Macintosh Toolbox Essentials, List Manager, "Defining
| Your Own List"): PROCEDURE MyListDef (lMessage: INTEGER; lSelect: BOOLEAN; VAR lRect: Rect; lCell: Cell; lDataOffset, lDataLen: INTEGER; lHandle: ListHandle).
| It counts its calls, keeps the first message, the list and the rectangle it got, and notes lCloseMsg.
	.include "lnew2.inc"
	.text
ldef:
	link a6,#0
	addq.w #1,G_CALLS(a5)
	cmp.w #1,G_CALLS(a5)
	bne 1f
	move.w 26(a6),G_SEEN(a5)
	move.l 8(a6),G_LISTARG(a5)
	move.l 20(a6),a0
	move.l (a0),G_RECT0(a5)
	move.l 4(a0),G_RECT0 + 4(a5)
1:	cmp.w #3,26(a6)				| lCloseMsg
	bne 2f
	move.w #1,G_CLOSED(a5)
2:	unlk a6
	move.l (sp)+,a0
	add.w #20,sp				| the parameters: 2 + 2 + 4 + 4 + 2 + 2 + 4 bytes
	jmp (a0)
