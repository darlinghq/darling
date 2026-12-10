| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window stacking fixture stack1, a 24-bit application. It makes window A in front of all the windows, window B behind all the
| windows (behind NIL) and window C behind A (in front of B), all visible and overlapping, writes the window list to the file "STACK1.result",
| and waits for events for HOLD_PASSES passes so that the windows can be looked at (Inside Macintosh volume I, Window Manager: NewWindow).
	.include "stack1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro MAKE rect, title, behind, field
	clr.l -(sp)
	clr.l -(sp)			| storage: in the application's heap
	pea \rect(pc)
	pea \title(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l \behind,-(sp)
	clr.w -(sp)			| no close box
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_RECORD + \field(a5)
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_RECORD + R_STAGE(a5)
	MAKE rect_a, title_a, #-1, R_A
	move.w #2,G_RECORD + R_STAGE(a5)
	MAKE rect_b, title_b, #0, R_B
	move.w #3,G_RECORD + R_STAGE(a5)
	MAKE rect_c, title_c, G_RECORD + R_A(a5), R_C

	| the window list: FrontWindow, then nextWindow of each
	move.w #4,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	.word _FrontWindow
	move.l (sp)+,a0
	lea G_RECORD + R_LIST(a5),a1
	moveq #3,d0
list_loop:
	move.l a0,(a1)+
	move.l a0,d1
	beq.s list_done
	move.l WIN_NEXT(a0),a0
	dbra d0,list_loop
list_done:
	move.w #5,G_RECORD + R_STAGE(a5)
	bsr write_result

	move.w #HOLD_PASSES,d6
	beq.s done
hold_loop:
	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	subq.w #1,d6
	bne.s hold_loop
done:
	.word _ExitToShell

write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
20:	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even
rect_a:		.word 80, 100, 220, 300		| top, left, bottom, right (global)
rect_b:		.word 60, 60, 260, 400
rect_c:		.word 100, 140, 240, 340
title_a:	.byte 5
	.ascii "front"
title_b:	.byte 4
	.ascii "back"
title_c:	.byte 3
	.ascii "mid"
	.even
result_name:	.byte 13
	.ascii "STACK1.result"
