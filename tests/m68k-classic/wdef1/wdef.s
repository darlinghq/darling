| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'WDEF' 128 of the window definition fixture wdef1: a window definition function (Inside Macintosh volume I, Window Manager, "Defining
| Your Own Windows"), FUNCTION MyWindow(varCode: INTEGER; theWindow: WindowPtr; message: INTEGER; param: LONGINT): LONGINT, which
| draws nothing and counts its messages in ApplScratch (wdef1.inc). Its result is 0.
	.include "wdef1.inc"
	.text
	move.l (sp)+,a0			| the return address
	move.l (sp)+,d1			| param
	move.w (sp)+,d0			| message
	move.l (sp)+,a1			| theWindow
	move.w (sp)+,d2			| varCode
	clr.l (sp)			| the result
	cmp.w #6,d0
	bhi 1f
	lea SCRATCH,a2
	addq.b #1,0(a2,d0.w)
	cmp.w #MSG_NEW,d0
	bne 1f
	move.b d2,S_VARCODE(a2)
	move.l a1,S_WINDOW(a2)
1:	jmp (a0)
