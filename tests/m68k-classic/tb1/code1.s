| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Toolbox fixture tb1, an application with 24-bit addressing (no is32BitCompatible flag in SIZE). It calls SetGrowZone; UnpackBits
| with two pointer variables whose high bytes hold flags (a locked handle's master pointer, as 24-bit applications use them); makes a window in
| storage of its own and reads portRect from the storage, takes the update event (whose message is the storage), calls InvalRect and
| ValidRect on the current port; makes a second window behind all the others. Writes the result record to the file "TB1.result" and
| waits for events for HOLD_PASSES passes (so that the windows can be examined), then calls _ExitToShell.
	.include "tb1.inc"
	.text
seg1_start:
	.word 0, 1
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

	| SetGrowZone with a routine of our own (the routine is never called)
	move.w #1,G_RECORD + R_STAGE(a5)
	lea grow_zone(pc),a0
	.word _SetGrowZone

	| UnpackBits: the packed data are a literal of 4 bytes and a run of 4: "ABCDZZZZ". The pointer variables hold the addresses with
	| the flag bit 7 of the high byte set.
	move.w #2,G_RECORD + R_STAGE(a5)
	lea packed(pc),a0
	lea G_PACKED(a5),a1
	move.l (a0)+,(a1)+
	move.l (a0)+,(a1)+
	lea G_PACKED(a5),a0
	move.l a0,G_SRCP(a5)
	bset #7,G_SRCP(a5)
	lea G_OUT(a5),a0
	clr.l (a0)
	clr.l 4(a0)
	move.l a0,G_DSTP(a5)
	bset #7,G_DSTP(a5)
	pea G_SRCP(a5)
	pea G_DSTP(a5)
	move.w #8,-(sp)
	.word _UnpackBits
	move.l G_OUT(a5),G_RECORD + R_OUT(a5)
	move.l G_OUT + 4(a5),G_RECORD + R_OUT + 4(a5)
	lea G_PACKED(a5),a0
	move.l G_SRCP(a5),d0
	sub.l a0,d0
	move.l d0,G_RECORD + R_SRCD(a5)
	lea G_OUT(a5),a0
	move.l G_DSTP(a5),d0
	sub.l a0,d0
	move.l d0,G_RECORD + R_DSTD(a5)

	| window A in storage of our own
	move.w #3,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	lea G_WRECA(a5),a0
	move.l a0,-(sp)
	move.l a0,G_RECORD + R_STORAGE(a5)
	pea rect_a(pc)
	pea title_a(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front of all the windows
	clr.w -(sp)			| no close box
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_RECORD + R_WIN(a5)
	lea G_WRECA(a5),a0
	move.l 16(a0),G_RECORD + R_PORTRECT(a5)
	move.l 20(a0),G_RECORD + R_PORTRECT + 4(a5)
	move.l G_RECORD + R_WIN(a5),-(sp)
	.word _SetPort

	| the update event of the new window
	move.w #4,G_RECORD + R_STAGE(a5)
	bsr poll_update
	move.w d0,G_RECORD + R_FOUND1(a5)
	beq 1f
	move.l G_EVENT + 2(a5),G_RECORD + R_EVT1(a5)
	bsr end_update
1:
	| InvalRect: the rectangle is in the update region of the window (its updateRgn field, read from the storage)
	move.w #5,G_RECORD + R_STAGE(a5)
	pea inval_rect(pc)
	.word _InvalRect
	bsr in_update_rgn
	move.w d0,G_RECORD + R_FOUND2(a5)
	bsr poll_update
	beq 2f
	bsr end_update
2:
	| InvalRect, then ValidRect of the same rectangle: it is not
	move.w #6,G_RECORD + R_STAGE(a5)
	pea inval_rect(pc)
	.word _InvalRect
	pea inval_rect(pc)
	.word _ValidRect
	bsr in_update_rgn
	move.w d0,G_RECORD + R_FOUND3(a5)
	bsr poll_update			| the event that InvalRect queued may still come
	beq 3f
	bsr end_update
3:
	| window B, larger than A, behind all the windows (NIL): A stays the front window
	move.w #7,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	lea G_WRECB(a5),a0
	move.l a0,-(sp)
	pea rect_b(pc)
	pea title_b(pc)
	move.w #0x0100,-(sp)
	clr.w -(sp)
	clr.l -(sp)			| behind all the windows
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	addq.l #4,sp
	clr.l -(sp)
	.word _FrontWindow
	move.l (sp)+,G_RECORD + R_FRONT(a5)
	move.w #8,G_RECORD + R_STAGE(a5)
	bsr write_result

	.if HOLD_PASSES
	move.w #HOLD_PASSES - 1,d6
hold_loop:
	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	dbra d6,hold_loop
	.endif
	.word _ExitToShell

| d0 = 1 if an update event for the current window came within 20 passes of 3 ticks, its record in G_EVENT
poll_update:
	moveq #19,d7
1:	subq.l #2,sp
	move.w #0x0040,-(sp)		| only update events
	pea G_EVENT(a5)
	move.l #3,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	tst.b (sp)
	addq.l #2,sp
	bne 2f
	dbra d7,1b
	moveq #0,d0
	rts
2:	moveq #1,d0
	rts

| d0 = 1 if inval_rect is in the update region of window A: RectInRgn(inval_rect, updateRgn of the record in the storage)
in_update_rgn:
	subq.l #2,sp
	pea inval_rect(pc)
	move.l G_RECORD + R_WIN(a5),a0
	move.l UPDATERGN(a0),-(sp)
	.word _RectInRgn
	move.w (sp)+,d0
	lsr.w #8,d0
	rts

| BeginUpdate and EndUpdate of the window the event named
end_update:
	move.l G_EVENT + 2(a5),-(sp)
	.word _BeginUpdate
	move.l G_EVENT + 2(a5),-(sp)
	.word _EndUpdate
	rts

grow_zone:
	moveq #0,d0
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
packed:		.byte 3, 0x41, 0x42, 0x43, 0x44, 0xFD, 0x5A, 0	| a literal of 4 bytes, a run of 4 bytes
rect_a:		.word 60, 60, 160, 200		| top, left, bottom, right
rect_b:		.word 30, 30, 330, 330
inval_rect:	.word 10, 10, 30, 40
title_a:	.byte 5
	.ascii "front"
title_b:	.byte 4
	.ascii "back"
	.even
result_name:	.byte 10
	.ascii "TB1.result"
