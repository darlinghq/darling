| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| The 'CDEF' resource 120 of the cdefpk1 fixture: a control definition function (Inside Macintosh: Macintosh Toolbox Essentials, Control Manager, "Defining Your
| Own Control"): FUNCTION MyControl (varCode: INTEGER; theControl: ControlHandle; message: INTEGER; param: LONGINT): LONGINT. It counts its calls, keeps the first
| message and answers 0 to all. The resource file holds these bytes with every bit flipped.
	.include "cdefpk1.inc"
	.text
cdef:
	link a6,#0
	addq.w #1,G_CALLS(a5)
	cmp.w #1,G_CALLS(a5)
	bne 1f
	move.w 12(a6),G_FIRST(a5)
1:	clr.l 20(a6)				| the result
	unlk a6
	move.l (sp)+,a0
	add.w #12,sp				| the parameters: 2 + 4 + 2 + 4 bytes
	jmp (a0)
