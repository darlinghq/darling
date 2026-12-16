| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic screen window fixture cscreen2, a 24-bit application (Inside Macintosh volume I, Window Manager).
| Part 1: it makes six windows, each in front of the ones before: R (rDocProc), X (dBoxProc), P (plainDBox), S (altDBoxProc), D
| (documentProc with a close box) and Z (zoomDocProc with a close box, in front of D and overlapping it), records the window list and
| what FindWindow says at ten global points, lets the event loop run and writes the record and the screen's pixels to CSCR2.p1.
| Part 2: SendBehind(Z, NIL), then the update and activate events that come; HideWindow(D), then the events that come; written with the
| screen's pixels to CSCR2.p2. Then SelectWindow(Z).
| Part 3: for at most 3 mouse-downs or HOLD_PASSES passes of 6 ticks: DragWindow in a title bar, GrowWindow and SizeWindow in a size
| box, TrackGoAway in a close box; then Z's place and size, written to CSCR2.p3.
	.include "cscreen2.inc"
	.text
seg1_start:
	.word 0, 1

	.macro MAKE rect, title, proc, goaway, field
	clr.l -(sp)
	clr.l -(sp)			| storage: in the application's heap
	pea \rect(pc)
	pea \title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #\proc,-(sp)
	move.l #-1,-(sp)		| in front of all the windows
	move.w #\goaway,-(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_R1 + R1_WINDOWS + \field(a5)
	.endm

	.set W_Z, 0
	.set W_D, 4
	.set W_R, 8
	.set W_X, 12
	.set W_P, 16
	.set W_S, 20

main:
	lea G_WIN(a5),a0		| the application's globals below the QuickDraw globals
	move.w #(G_R1 + R1_SIZE - G_WIN) / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R1 + R1_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_R1 + R1_STAGE(a5)
	MAKE rect_r, title_r, 16, 0, W_R
	MAKE rect_x, title_x, 1, 0, W_X
	MAKE rect_p, title_p, 2, 0, W_P
	MAKE rect_s, title_s, 3, 0, W_S
	MAKE rect_d, title_d, 0, 0x0100, W_D
	MAKE rect_z, title_z, 8, 0x0100, W_Z

	move.w #2,G_R1 + R1_STAGE(a5)
	lea G_R1 + R1_LIST(a5),a1
	bsr record_list

	| FindWindow at the global points
	move.w #3,G_R1 + R1_STAGE(a5)
	lea points(pc),a2
	lea G_R1 + R1_FIND(a5),a3
	moveq #FIND_COUNT - 1,d7
find_loop:
	clr.w -(sp)
	move.l (a2)+,-(sp)		| the point, v then h
	pea 2(a3)			| VAR whichWindow
	.word _FindWindow
	move.w (sp)+,(a3)
	addq.l #6,a3
	dbra d7,find_loop

	| let the event loop run (the events of the windows that were made go), then the screen
	move.w #4,G_R1 + R1_STAGE(a5)
	lea G_R2(a5),a2			| (overwritten below)
	move.w #SETTLE_PASSES,d6
	bsr collect
	lea G_QD_SCREENBITS(a5),a0
	lea G_R1 + R1_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	move.w #5,G_R1 + R1_STAGE(a5)
	lea name_p1(pc),a1
	lea G_R1(a5),a2
	move.l #R1_SIZE,d3
	moveq #1,d4
	bsr write_file

	| part 2: SendBehind(Z, NIL), the events, the list; HideWindow(D), the events
	lea G_R2(a5),a0
	moveq #R2_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l G_R1 + R1_WINDOWS + W_Z(a5),-(sp)
	clr.l -(sp)
	.word _SendBehind
	lea G_R2 + R2_SEND(a5),a2
	move.w #COLLECT_PASSES,d6
	bsr collect
	lea G_R2 + R2_LIST(a5),a1
	bsr record_list
	move.l G_R1 + R1_WINDOWS + W_D(a5),-(sp)
	.word _HideWindow
	lea G_R2 + R2_HIDE(a5),a2
	move.w #COLLECT_PASSES,d6
	bsr collect
	lea name_p2(pc),a1
	lea G_R2(a5),a2
	move.l #R2_SIZE,d3
	moveq #1,d4
	bsr write_file

	| part 3: Z in front again, then the mouse
	move.l G_R1 + R1_WINDOWS + W_Z(a5),-(sp)
	.word _SelectWindow
	move.w #HOLD_PASSES,d6
	beq part3_done
part3_loop:
	cmp.w #3,G_R3 + R3_DOWNS(a5)
	bge part3_done
	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #6,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	tst.w d0
	beq 9f
	move.w G_EVENT(a5),d0
	cmp.w #UPDATE_EVT,d0
	bne 1f
	bsr update_one
	bra 9f
1:	cmp.w #MOUSE_DOWN,d0
	bne 9f
	bsr mouse_down
9:	subq.w #1,d6
	bne part3_loop
part3_done:
	move.l G_R1 + R1_WINDOWS + W_Z(a5),-(sp)
	.word _SetPort
	clr.l G_PT(a5)
	pea G_PT(a5)
	.word _LocalToGlobal
	move.l G_PT(a5),G_R3 + R3_ORIGIN(a5)
	move.l G_R1 + R1_WINDOWS + W_Z(a5),a0
	move.l PORT_RECT(a0),G_R3 + R3_PORTRECT(a5)
	move.l PORT_RECT + 4(a0),G_R3 + R3_PORTRECT + 4(a5)
	lea name_p3(pc),a1
	lea G_R3(a5),a2
	moveq #R3_SIZE,d3
	moveq #0,d4
	bsr write_file
	.word _ExitToShell

| A mouse-down of part 3: FindWindow, then what the part calls for; the part goes in the record
mouse_down:
	clr.w -(sp)
	move.l G_EVENT + 10(a5),-(sp)	| where
	pea G_WIN(a5)
	.word _FindWindow
	move.w (sp)+,d0
	move.w G_R3 + R3_DOWNS(a5),d1
	add.w d1,d1
	lea G_R3 + R3_PARTS(a5),a0
	move.w d0,(a0,d1.w)
	addq.w #1,G_R3 + R3_DOWNS(a5)
	cmp.w #IN_DRAG,d0
	bne 1f
	move.l G_WIN(a5),-(sp)
	move.l G_EVENT + 10(a5),-(sp)
	pea drag_bounds(pc)
	.word _DragWindow
	rts
1:	cmp.w #IN_GROW,d0
	bne 2f
	clr.l -(sp)
	move.l G_WIN(a5),-(sp)
	move.l G_EVENT + 10(a5),-(sp)
	pea grow_bounds(pc)
	.word _GrowWindow
	move.l (sp)+,d0
	move.l d0,G_R3 + R3_GROW(a5)
	beq 9f
	move.l G_WIN(a5),-(sp)
	move.w d0,-(sp)			| the width (low word)
	swap d0
	move.w d0,-(sp)			| the height (high word)
	move.b #1,-(sp)			| fUpdate
	.word _SizeWindow
	rts
2:	cmp.w #IN_GO_AWAY,d0
	bne 9f
	clr.w -(sp)
	move.l G_WIN(a5),-(sp)
	move.l G_EVENT + 10(a5),-(sp)
	.word _TrackGoAway
	move.w (sp)+,G_R3 + R3_GOAWAY(a5)
9:	rts

| The window list from FrontWindow into the 7 longs at a1 (NIL ends it)
record_list:
	clr.l -(sp)
	.word _FrontWindow
	move.l (sp)+,a0
	moveq #6,d0
1:	move.l a0,(a1)+
	move.l a0,d1
	beq.s 2f
	move.l WIN_NEXT(a0),a0
	dbra d0,1b
2:	rts

| d6 passes of the event loop of 1 tick: each update and activate event goes to the 8-byte entries at a2 (at most EVENT_COUNT); an
| update event is answered with BeginUpdate and EndUpdate
collect:
	moveq #0,d7			| the events taken
1:	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #1,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	tst.w d0
	beq 3f
	move.w G_EVENT(a5),d0
	cmp.w #UPDATE_EVT,d0
	beq 2f
	cmp.w #ACTIVATE_EVT,d0
	bne 3f
2:	cmp.w #EVENT_COUNT,d7
	bge 4f
	move.w d0,(a2)+
	move.l G_EVENT + 2(a5),(a2)+
	move.w G_EVENT + 14(a5),(a2)+
	addq.w #1,d7
4:	cmp.w #UPDATE_EVT,d0
	bne 3f
	bsr update_one
3:	subq.w #1,d6
	bne 1b
	rts

update_one:
	move.l G_EVENT + 2(a5),-(sp)
	.word _BeginUpdate
	move.l G_EVENT + 2(a5),-(sp)
	.word _EndUpdate
	rts

| Writes d3 bytes from a2, and with d4 non-zero the screen's pixels after them, to the file named by a1
write_file:
	move.l a1,-(sp)
	bsr clear_pb
	move.l (sp),G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	move.l (sp)+,a1
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	move.l a2,G_PB + IO_BUFFER(a5)
	move.l d3,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	tst.w d4
	beq 15f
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
	move.l d3,G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
15:	lea G_PB(a5),a0
	.word _Close
20:	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

	.even
| the content rectangles (top, left, bottom, right, global)
rect_z:		.word 80, 160, 220, 360
rect_d:		.word 60, 20, 200, 220
rect_r:		.word 240, 20, 320, 140
rect_x:		.word 250, 180, 320, 300
rect_p:		.word 40, 400, 100, 480
rect_s:		.word 130, 400, 200, 480
drag_bounds:	.word 24, 4, 338, 508
grow_bounds:	.word 64, 64, 342, 512
| the FindWindow points (v, h): Z's title bar, close box, zoom box and size box; where D's close box would be (D is inactive); D's
| content; Z's shadow; the frame of X; X's content; the menu bar
points:		.word 70, 260
		.word 70, 172
		.word 70, 347
		.word 215, 355
		.word 50, 32
		.word 150, 100
		.word 221, 300
		.word 245, 240
		.word 280, 240
		.word 5, 5
title_z:	.byte 4
	.ascii "zoom"
title_d:	.byte 3
	.ascii "doc"
title_r:	.byte 5
	.ascii "round"
title_x:	.byte 1
	.ascii "x"
title_p:	.byte 1
	.ascii "p"
title_s:	.byte 1
	.ascii "s"
	.even
name_p1:	.byte 8
	.ascii "CSCR2.p1"
	.even
name_p2:	.byte 8
	.ascii "CSCR2.p2"
	.even
name_p3:	.byte 8
	.ascii "CSCR2.p3"
