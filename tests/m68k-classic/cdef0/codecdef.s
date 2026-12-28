| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| The 'CDEF' resource 128 of the cdef0 fixture: a control definition that hands every message to the System's standard button definition,
| the 'CDEF' resource 0: GetResource, HLock, a JSR with the parameters it got, HUnlock, and the standard definition's result is its own.
	.include "cdef0.inc"
	.text
cdef:
	link a6,#0
	move.l a2,-(sp)
	clr.l 20(a6)				| the result
	move.w 12(a6),d0			| the message
	move.w G_MASK(a5),d1
	bset d0,d1
	move.w d1,G_MASK(a5)
	addq.w #1,G_CALLS(a5)
	clr.l -(sp)
	move.l #0x43444546,-(sp)		| 'CDEF'
	clr.w -(sp)				| ID 0
	.word _GetResource
	move.l (sp)+,a2
	move.l a2,d0
	bne 1f
	addq.w #1,G_NOCDEF(a5)
	bra 9f
1:	move.l a2,a0
	.word 0xA029				| HLock
	clr.l -(sp)				| the result
	move.w 18(a6),-(sp)			| varCode
	move.l 14(a6),-(sp)			| theControl
	move.w 12(a6),-(sp)			| message
	move.l 8(a6),-(sp)			| param
	move.l (a2),a0
	jsr (a0)
	move.l (sp)+,20(a6)
	addq.w #1,G_DONE(a5)
	move.l a2,a0
	.word 0xA02A				| HUnlock
9:	move.l (sp)+,a2
	unlk a6
	move.l (sp)+,a0
	add.w #12,sp				| the parameters: 4 + 2 + 4 + 2 bytes
	jmp (a0)
