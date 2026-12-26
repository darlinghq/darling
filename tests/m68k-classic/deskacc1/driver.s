| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| A small desk-accessory DRVR fixture. Its open routine creates a system window; goodBye and close dispose it.
	.text
	.word 0x6000              | dNeedTime | dNeedLock
	.word 6                   | dCtlDelay
	.word 0                   | dCtlEMask
	.word 0                   | dCtlMenu
	.word open_entry
	.word prime_entry
	.word control_entry
	.word status_entry
	.word close_entry
	.byte 13,0
	.ascii "Desk Fixture"
	.even

open_entry:
	move.l a1,a4
	clr.l -(sp)               | result slot
	clr.l -(sp)               | wStorage
	pea bounds(pc)
	pea title(pc)
	move.b #1,-(sp)
	move.w #0,-(sp)           | documentProc
	move.l #-1,-(sp)          | in front
	move.b #1,-(sp)           | go-away box
	clr.l -(sp)
	.word 0xA913              | NewWindow
	move.l (sp)+,a0
	move.l a0,30(a4)          | dCtlWindow
	beq 1f
	move.w 24(a4),108(a0)     | windowKind = dCtlRefNum
1:	moveq #0,d0
	rts

prime_entry:
status_entry:
	moveq #0,d0
	rts

control_entry:
	cmp.w #-1,26(a0)          | goodBye
	bne 1f
	bsr dispose_window
1:	moveq #0,d0
	rts

close_entry:
	bsr dispose_window
	moveq #0,d0
	rts

dispose_window:
	move.l 30(a1),d0
	beq 1f
	move.l d0,-(sp)
	.word 0xA914              | DisposeWindow
	clr.l 30(a1)
1:	rts

bounds:
	.word 60,80,240,400
title:
	.byte 12
	.ascii "Desk Fixture"
	.even
