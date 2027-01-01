| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1: creates a resource file, adds a resource to it, changes the resource's bytes without saying so, and ends without
| closing or updating the file: by ExitToShell (ENDING 0), by returning from main (1) or by an illegal instruction (2).
	.include "quitres1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	pea new_name(pc)
	.word _CreateResFile
	clr.w -(sp)
	pea new_name(pc)
	.word _OpenResFile
	addq.l #2,sp
	moveq #4,d0
	.word _NewHandle
	move.l a0,a3
	move.l (a3),a0
	move.l #0x11111111,(a0)
	move.l a3,-(sp)
	move.l #0x54535431,-(sp)
	move.w #128,-(sp)
	pea empty_name(pc)
	.word _AddResource
	move.l (a3),a0
	move.l #0x12345678,(a0)
	.if ENDING == 0
	.word _ExitToShell
	.endif
	.if ENDING == 2
	illegal
	.endif
	rts
new_name:
	.byte 11
	.ascii "quitres.out"
empty_name:
	.byte 0, 0
