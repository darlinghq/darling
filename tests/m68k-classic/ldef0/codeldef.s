| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| The 'LDEF' resource 128 of the ldef0 fixture: a list definition that hands every message to the System's standard definition, the 'LDEF' resource 0, as a
| wrapper list definition does (Inside Macintosh: Macintosh Toolbox Essentials, List Manager, "Defining Your Own List"): GetResource, HLock, a JSR with
| the parameters it got, HUnlock. It notes the messages it got and how often LDEF 0 returned.
	.include "ldef0.inc"
	.text
ldef:
	link a6,#0
	move.l a2,-(sp)
	move.w 26(a6),d0
	move.w G_MASK(a5),d1
	bset d0,d1
	move.w d1,G_MASK(a5)
	addq.w #1,G_CALLS(a5)
	clr.l -(sp)
	move.l #0x4C444546,-(sp)		| 'LDEF'
	clr.w -(sp)				| ID 0
	.word _GetResource
	move.l (sp)+,a2
	move.l a2,d0
	bne 1f
	addq.w #1,G_NOLDEF(a5)
	bra 9f
1:	move.l a2,a0
	.word 0xA029				| HLock
	move.w 26(a6),-(sp)
	move.w 24(a6),-(sp)
	move.l 20(a6),-(sp)
	move.l 16(a6),-(sp)
	move.w 14(a6),-(sp)
	move.w 12(a6),-(sp)
	move.l 8(a6),-(sp)
	move.l (a2),a0
	jsr (a0)
	addq.w #1,G_DONE(a5)
	move.l a2,a0
	.word 0xA02A				| HUnlock
9:	move.l (sp)+,a2
	unlk a6
	move.l (sp)+,a0
	add.w #20,sp				| the parameters: 2 + 2 + 4 + 4 + 2 + 2 + 4 bytes
	jmp (a0)
