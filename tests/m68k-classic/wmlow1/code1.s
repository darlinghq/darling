| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Window Manager low-level routines fixture wmlow1 (Inside Macintosh volume I and Macintosh Toolbox Essentials, Window
| Manager, "Low-Level Routines"). Two document windows: A, content (60, 40, 200, 300), and B in front of it, content
| (100, 100, 250, 400), which covers the bottom right of A. Then:
|   CalcVis(A): the visible region of A's port has the local point (10, 10), which no window covers; the point (90, 160), under B,
|     is not in it on the classic screen (the content less the windows in front) and is in it with the windows of the window
|     system (which composites them: nothing covers a window's port);
|   CalcVisBehind(A, rgn): the same;
|   PaintOne(A, rgn), rgn all of both windows: A gets an update event (and B none, on the classic screen);
|   PaintBehind(B, rgn): both get one;
|   PaintOne(NIL, rgn): the desktop, comes back.
|   CheckUpdate finds invalid windows from front to back and returns FALSE after both are handled;
|   BeginUpdate clips the visible region to the update region and clears that old region, while EndUpdate restores visibility and
|     leaves an invalidation made during the update pending.
| The record goes to WMLOW.r1.
	.include "wmlow1.inc"
	.text
seg1_start:
	.word 0, 1

	| NewWindow(NIL, rect, title, TRUE, documentProc, -1, FALSE, 0) into the long at \out(a5)
	.macro WINDOW out, tl, br
	move.l #\tl,G_RECT(a5)
	move.l #\br,G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.b #1,-(sp)
	move.w #DOCUMENT_PROC,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,\out(a5)
	.endm

	| PtInRgn(pt, A's visRgn) into the word at \out(a5)
	.macro VISPT out, pt
	clr.w -(sp)
	move.l #\pt,-(sp)
	move.l G_A(a5),a0
	move.l WP_VISRGN(a0),-(sp)
	.word _PtInRgn
	move.b (sp)+,d0
	and.w #1,d0
	move.w d0,\out(a5)
	.endm

	| PtInRgn(pt, A's updateRgn) into the word at \out(a5)
	.macro UPDPT out, pt
	clr.w -(sp)
	move.l #\pt,-(sp)
	move.l G_A(a5),a0
	move.l WP_UPDATERGN(a0),-(sp)
	.word _PtInRgn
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

	move.w #1,G_R + R_STAGE(a5)
	WINDOW G_A, 0x003C0028, 0x00C8012C
	WINDOW G_B, 0x00640064, 0x00FA0190
	tst.l G_A(a5)
	beq done
	tst.l G_B(a5)
	beq done
	bsr drain
	clr.l -(sp)
	.word _NewRgn
	move.l (sp)+,G_RGN(a5)
	move.l #0x0032001E,G_RECT(a5)		| (50, 30, 260, 410): all of A and B
	move.l #0x0104019A,G_RECT + 4(a5)
	move.l G_RGN(a5),-(sp)
	pea G_RECT(a5)
	.word _RectRgn

	move.w #2,G_R + R_STAGE(a5)
	move.l G_A(a5),-(sp)
	.word _CalcVis
	VISPT G_R + R_OPEN_A, 0x000A000A
	VISPT G_R + R_COVERED_A, 0x005A00A0

	move.w #3,G_R + R_STAGE(a5)
	move.l G_A(a5),-(sp)
	move.l G_RGN(a5),-(sp)
	.word _CalcVisBehind
	VISPT G_R + R_BEHIND_OPEN, 0x000A000A
	VISPT G_R + R_BEHIND_COVERED, 0x005A00A0

	move.w #4,G_R + R_STAGE(a5)
	bsr drain
	move.l G_A(a5),-(sp)
	move.l G_RGN(a5),-(sp)
	.word _PaintOne
	bsr drain
	move.w d3,G_R + R_ONE_A(a5)
	move.w d4,G_R + R_ONE_B(a5)

	move.w #5,G_R + R_STAGE(a5)
	move.l G_B(a5),-(sp)
	move.l G_RGN(a5),-(sp)
	.word _PaintBehind
	bsr drain
	move.w d3,G_R + R_BEHIND_A(a5)
	move.w d4,G_R + R_BEHIND_B(a5)

	move.w #6,G_R + R_STAGE(a5)
	clr.l -(sp)
	move.l G_RGN(a5),-(sp)
	.word _PaintOne
	move.w #1,G_R + R_DESK(a5)
	move.w #7,G_R + R_STAGE(a5)

	| Both windows need an update: the one in front is reported first, then A, then there is none.
	bsr drain
	move.l G_A(a5),-(sp)
	.word _SetPort
	pea update_rect(pc)
	.word _InvalRect
	move.l G_B(a5),-(sp)
	.word _SetPort
	pea update_rect(pc)
	.word _InvalRect
	bsr check_update
	cmp.l G_B(a5),d5
	bne 10f
	move.w d0,G_R + R_CHECK_B(a5)
10:	tst.w d0
	beq 11f
	move.l d5,-(sp)
	.word _BeginUpdate
	move.l d5,-(sp)
	.word _EndUpdate
11:	bsr check_update
	cmp.l G_A(a5),d5
	bne 12f
	move.w d0,G_R + R_CHECK_A(a5)
12:	tst.w d0
	beq 13f
	move.l d5,-(sp)
	.word _BeginUpdate
	move.l d5,-(sp)
	.word _EndUpdate
13:	bsr check_update
	eor.w #1,d0
	move.w d0,G_R + R_CHECK_NONE(a5)
	move.w #8,G_R + R_STAGE(a5)

	| The update cycle uses two disjoint rectangles so an invalidation made after BeginUpdate can be distinguished from the old one.
	move.l G_A(a5),-(sp)
	.word _SetPort
	pea update_rect(pc)
	.word _InvalRect
	bsr check_update
	cmp.l G_A(a5),d5
	bne 14f
	move.w d0,G_R + R_CYCLE_EVENT(a5)
14:	move.l G_A(a5),-(sp)
	.word _BeginUpdate
	VISPT G_R + R_CYCLE_IN, 0x000F000F
	VISPT G_R + R_CYCLE_OUT, 0x000F0028
	eor.w #1,G_R + R_CYCLE_OUT(a5)
	UPDPT G_R + R_CYCLE_EMPTY, 0x000F000F
	eor.w #1,G_R + R_CYCLE_EMPTY(a5)
	pea during_rect(pc)
	.word _InvalRect
	move.l G_A(a5),-(sp)
	.word _EndUpdate
	VISPT G_R + R_CYCLE_RESTORE, 0x000F0028
	UPDPT G_R + R_CYCLE_PRESERVE, 0x003C0014
	bsr check_update
	tst.w d0
	beq 15f
	move.l d5,-(sp)
	.word _BeginUpdate
	move.l d5,-(sp)
	.word _EndUpdate
15:	move.w #9,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

| Takes the update events for 60 calls of GetNextEvent, each one answered with BeginUpdate and EndUpdate: d3 counts A's, d4 B's
drain:
	moveq #0,d3
	moveq #0,d4
	move.w #60,d6
1:	clr.w -(sp)
	move.w #UPDATE_MASK,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	move.b (sp)+,d0
	beq 2f
	cmp.w #UPDATE_EVT,G_EVENT(a5)
	bne 2f
	move.l G_EVENT + 2(a5),d5
	cmp.l G_A(a5),d5
	bne 3f
	addq.w #1,d3
3:	cmp.l G_B(a5),d5
	bne 4f
	addq.w #1,d4
4:	move.l d5,-(sp)
	.word _BeginUpdate
	move.l d5,-(sp)
	.word _EndUpdate
2:	subq.w #1,d6
	bne 1b
	rts

| CheckUpdate(&event): d0 is its Boolean result as a word, d5 the event's message.
check_update:
	clr.w -(sp)
	pea G_EVENT(a5)
	.word _CheckUpdate
	move.b (sp)+,d0
	and.w #1,d0
	move.l G_EVENT + 2(a5),d5
	rts

| Writes the record to WMLOW.r1
write_file:
	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea name_r1(pc),a1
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
title:	.byte 1
	.ascii "W"
	.even
name_r1:	.byte 8
	.ascii "WMLOW.r1"
	.even
update_rect:	.word 10, 10, 30, 30
during_rect:	.word 50, 10, 70, 30
