| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic screen fixture cscreen1, a 24-bit application. It makes window A in front of all the windows, window B behind all
| the windows and window C behind A, overlapping (Inside Macintosh volume I, Window Manager: NewWindow), paints A and B black and erases C,
| records the screen (qd.screenBits), MBarHeight, the window list, the global position of A's local origin and what FindWindow says at six
| global points, lets the event loop run so that the screen is painted, and writes the record and the screen's pixels to "CSCR1.result".
| Then it waits for events for HOLD_PASSES passes of 6 ticks so that the screen can be looked at.
	.include "cscreen1.inc"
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

	| SetPort(window), then PaintRect or EraseRect of its portRect
	.macro FILL field, trap
	move.l G_RECORD + \field(a5),-(sp)
	.word _SetPort
	move.l G_RECORD + \field(a5),a0
	pea PORT_RECT(a0)
	.word \trap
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
	MAKE rect_b, title_b, #0, R_B
	MAKE rect_c, title_c, G_RECORD + R_A(a5), R_C
	move.w #2,G_RECORD + R_STAGE(a5)
	FILL R_A, _PaintRect
	FILL R_B, _PaintRect
	FILL R_C, _EraseRect

	| the window list: FrontWindow, then nextWindow of each
	move.w #3,G_RECORD + R_STAGE(a5)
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

	| A's local origin in global coordinates, and its portBits.bounds
	move.w #4,G_RECORD + R_STAGE(a5)
	move.l G_RECORD + R_A(a5),-(sp)
	.word _SetPort
	clr.l G_PT(a5)
	pea G_PT(a5)
	.word _LocalToGlobal
	move.l G_PT(a5),G_RECORD + R_GLOBAL(a5)
	move.l G_RECORD + R_A(a5),a0
	move.l PORT_BOUNDS(a0),G_RECORD + R_ORIGIN(a5)

	| FindWindow at the global points
	move.w #5,G_RECORD + R_STAGE(a5)
	lea points(pc),a2
	lea G_RECORD + R_FIND(a5),a3
	moveq #FIND_COUNT - 1,d7
find_loop:
	clr.w -(sp)
	move.l (a2)+,-(sp)		| the point, v then h
	pea 2(a3)			| VAR whichWindow
	.word _FindWindow
	move.w (sp)+,(a3)
	addq.l #6,a3
	dbra d7,find_loop

	| let the event loop run, so that the windows are on the screen
	move.w #6,G_RECORD + R_STAGE(a5)
	move.w #SETTLE_PASSES,d6
settle_loop:
	moveq #1,d5
	bsr one_pass
	subq.w #1,d6
	bne.s settle_loop

	| the screen
	move.w #7,G_RECORD + R_STAGE(a5)
	lea G_QD_SCREENBITS(a5),a0
	lea G_RECORD + R_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	move.w LM_MBarHeight,G_RECORD + R_MBAR(a5)
	move.w #8,G_RECORD + R_STAGE(a5)
	bsr write_result

	move.w #HOLD_PASSES,d6
	beq.s done
hold_loop:
	moveq #6,d5
	bsr one_pass
	subq.w #1,d6
	bne.s hold_loop
done:
	.word _ExitToShell

| One pass of the event loop: WaitNextEvent(everyEvent, ..., d5 ticks, NIL)
one_pass:
	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l d5,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	rts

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
	| the pixels: rowBytes (without its flag bits) times the height, from baseAddr
	move.l G_QD_SCREENBITS(a5),G_PB + IO_BUFFER(a5)
	moveq #0,d0
	move.w G_QD_SCREENBITS + 4(a5),d0
	and.w #0x3FFF,d0
	move.w G_QD_SCREENBITS + 10(a5),d1
	sub.w G_QD_SCREENBITS + 6(a5),d1
	mulu d1,d0
	move.l d0,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l #RECORD_SIZE,G_PB + IO_POSOFFSET(a5)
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
| the FindWindow points (v, h): A's content, C's content below A, B's content, A's title bar, the desk, the menu bar
points:		.word 150, 200
		.word 230, 320
		.word 250, 80
		.word 70, 200
		.word 300, 450
		.word 5, 5
title_a:	.byte 5
	.ascii "front"
title_b:	.byte 4
	.ascii "back"
title_c:	.byte 3
	.ascii "mid"
	.even
result_name:	.byte 12
	.ascii "CSCR1.result"
