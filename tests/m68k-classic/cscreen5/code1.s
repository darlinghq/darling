| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the classic screen fixture cscreen5. A program that draws its own desk and a palette outside its document window: it
| makes a document window, then a document window as large as the screen (its content is screenBits.bounds, its title bar above the
| screen), both visible and both with behind = NIL, so that the screen-sized one is behind the document window. In the port of the
| screen-sized window it fills the port with a pattern of horizontal lines (its desk) and paints a black palette with a white hole at
| the left; it does it again in each update event of that window. Then it writes the record and the screen's pixels to CSCR5.m1.
| NewWindow with visible = TRUE shows the window (Inside Macintosh volume I, Window Manager): its port's visRgn is the part of its
| content that no window in front covers, so what it draws there is on the screen.
	.include "cscreen5.inc"
	.text
seg1_start:
	.word 0, 1

	| NewWindow(NIL, G_RECT, \title, TRUE, documentProc, NIL, \goaway, 0) into the long at \out(a5)
	.macro WINDOW out, title, goaway
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea \title(pc)
	move.b #1,-(sp)
	move.w #DOCUMENT_PROC,-(sp)
	clr.l -(sp)
	move.b #\goaway,-(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,\out(a5)
	.endm

	| EmptyRgn(the visRgn of the screen-sized window) into the word at \out(a5)
	.macro VISEMPTY out
	clr.w -(sp)
	move.l G_DESK(a5),a0
	move.l WP_VISRGN(a0),-(sp)
	.word _EmptyRgn
	move.b (sp)+,d0
	and.w #1,d0
	move.w d0,\out(a5)
	.endm

main:
	lea G_RECT(a5),a0
	move.w #(G_R + R_SIZE - G_RECT) / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| the document window, content (60, 160, 250, 480)
	move.w #1,G_R + R_STAGE(a5)
	move.l #0x003C00A0,G_RECT(a5)
	move.l #0x00FA01E0,G_RECT + 4(a5)
	WINDOW G_DOC, title_doc, 1
	tst.l G_DOC(a5)
	beq 9f

	| the screen-sized window, behind it
	move.w #2,G_R + R_STAGE(a5)
	move.l G_QD_SCREENBITS + 6(a5),G_RECT(a5)
	move.l G_QD_SCREENBITS + 10(a5),G_RECT + 4(a5)
	WINDOW G_DESK, title_none, 0
	tst.l G_DESK(a5)
	beq 9f
	move.w #3,G_R + R_STAGE(a5)
	VISEMPTY G_R + R_VIS_NEW
	move.l G_DESK(a5),-(sp)
	.word _SetPort
	bsr paint_desk

	move.w #SETTLE_PASSES,d6
	bsr event_loop
	VISEMPTY G_R + R_VIS_END
	move.w #4,G_R + R_STAGE(a5)
9:	lea G_QD_SCREENBITS(a5),a0
	lea G_R + R_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	lea name_m1(pc),a1
	bsr write_file
	.word _ExitToShell

| The desk and the palette, in the current port (the screen-sized window's)
paint_desk:
	move.l G_DESK(a5),a0
	pea WP_PORTRECT(a0)
	pea lines(pc)
	.word _FillRect
	move.l #0x0028000A,G_RECT(a5)		| the palette (40, 10, 250, 60), black
	move.l #0x00FA003C,G_RECT + 4(a5)
	pea G_RECT(a5)
	.word _PaintRect
	move.l #0x00320014,G_RECT(a5)		| its hole (50, 20, 100, 50), white
	move.l #0x00640032,G_RECT + 4(a5)
	pea G_RECT(a5)
	.word _EraseRect
	rts

| d6 passes of the event loop of 1 tick; an update event of the screen-sized window paints it again
event_loop:
	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #1,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	tst.w d0
	beq 2f
	cmp.w #UPDATE_EVT,G_EVENT(a5)
	bne 2f
	move.l G_EVENT + 2(a5),a2
	move.l a2,-(sp)
	.word _BeginUpdate
	cmp.l G_DESK(a5),a2
	bne 1f
	addq.w #1,G_R + R_UPDATES(a5)
	move.l a2,-(sp)
	.word _SetPort
	bsr paint_desk
1:	move.l a2,-(sp)
	.word _EndUpdate
2:	subq.w #1,d6
	bne event_loop
	rts

| Writes the record and the screen's pixels after it to the file named by a1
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
	lea G_R(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #R_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	move.l G_QD_SCREENBITS(a5),G_PB + IO_BUFFER(a5)
	moveq #0,d0
	move.w G_QD_SCREENBITS + 4(a5),d0
	and.w #0x3FFF,d0
	move.w G_QD_SCREENBITS + 10(a5),d1
	sub.w G_QD_SCREENBITS + 6(a5),d1
	mulu d1,d0
	move.l d0,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l #R_SIZE,G_PB + IO_POSOFFSET(a5)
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

	.even
| the program's desk pattern: black and white rows (the Window Manager's own desk is a gray of alternating pixels)
lines:	.byte 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00
title_doc:	.byte 3
	.ascii "Doc"
	.even
title_none:	.byte 0
	.even
name_m1:	.byte 8
	.ascii "CSCR5.m1"
