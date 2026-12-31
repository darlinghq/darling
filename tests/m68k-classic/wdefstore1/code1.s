| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the stored window definition fixture wdefstore1: a 68k application whose windows are windows of the window system. It makes a
| document window, stores its 'WDEF' 128 (wdef.s) in the windowDefProc field of the window's record (Inside Macintosh: Macintosh Toolbox
| Essentials, "The Window Record"), records the regions, asks FindWindow about a point of the new frame, and stores the window's own
| definition back. A second window, made without storage of the program's, gets the same store and is disposed of. What it finds goes to
| "WDSTORE1.result".
	.include "wdefstore1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.l G_COUNTS(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	clr.l -(sp)
	move.l #0x57444546,-(sp)	| 'WDEF'
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,G_OWN_DEF(a5)
	beq done

	| A: a document window (noGrowDocProc), its counts behind its refCon
	clr.l -(sp)
	pea G_WINDOW_A(a5)
	pea rect_a(pc)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #4,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	pea G_COUNTS(a5)
	.word _NewWindow
	tst.l (sp)+
	beq done
	bsr settle
	lea G_WINDOW_A(a5),a2
	bsr top_gap
	move.w d0,G_RECORD + R_GAP_A(a5)
	move.w #1,G_RECORD + R_STAGE(a5)

	move.l G_WINDOW_A + W_DEF_PROC(a5),G_SAVED_DEF(a5)
	move.l G_OWN_DEF(a5),G_WINDOW_A + W_DEF_PROC(a5)
	bsr settle
	lea G_WINDOW_A(a5),a2
	bsr top_gap
	move.w d0,G_RECORD + R_TOP_OWN(a5)
	bsr left_gap
	move.w d0,G_RECORD + R_LEFT_OWN(a5)
	move.w G_COUNTS + C_DRAWS(a5),G_RECORD + R_DRAWS(a5)
	| a point 2 above the content, 10 from its left
	move.l W_CONT_RGN(a2),a0
	bsr region
	move.w RGN_BBOX(a0),d0
	subq.w #2,d0
	swap d0
	move.w RGN_BBOX + 2(a0),d0
	add.w #10,d0
	clr.w -(sp)
	move.l d0,-(sp)
	pea G_FOUND(a5)
	.word _FindWindow
	move.w (sp)+,G_RECORD + R_HIT(a5)
	move.w #2,G_RECORD + R_STAGE(a5)

	move.l G_SAVED_DEF(a5),G_WINDOW_A + W_DEF_PROC(a5)
	bsr settle
	lea G_WINDOW_A(a5),a2
	bsr top_gap
	move.w d0,G_RECORD + R_GAP_BACK(a5)
	move.w #3,G_RECORD + R_STAGE(a5)

	clr.l -(sp)
	clr.l -(sp)
	pea rect_c(pc)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #4,-(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	pea G_COUNTS(a5)
	.word _NewWindow
	move.l (sp)+,d0
	beq done
	move.l d0,G_WINDOW_C(a5)
	bsr settle
	move.l G_WINDOW_C(a5),a2
	move.l G_OWN_DEF(a5),W_DEF_PROC(a2)
	bsr settle
	move.l G_WINDOW_C(a5),a2
	bsr top_gap
	move.w d0,G_RECORD + R_TOP_C(a5)
	move.w #4,G_RECORD + R_STAGE(a5)
	move.l G_WINDOW_C(a5),-(sp)
	.word _DisposeWindow
	move.w G_COUNTS + C_DISPOSES(a5),G_RECORD + R_DISPOSES(a5)
	move.w #5,G_RECORD + R_STAGE(a5)
done:
	bsr write_result
	.word _ExitToShell

| a few rounds of the event loop (no event is taken: the mask is 0)
settle:
	moveq #20,d3
1:	clr.b -(sp)
	clr.w -(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	addq.l #2,sp
	dbra d3,1b
	rts

| d0: the top (left) of the content region less the one of the structure region of the window record at a2
top_gap:
	move.l W_CONT_RGN(a2),a0
	bsr region
	move.w RGN_BBOX(a0),d4
	move.l W_STRUC_RGN(a2),a0
	bsr region
	sub.w RGN_BBOX(a0),d4
	move.w d4,d0
	rts

left_gap:
	move.l W_CONT_RGN(a2),a0
	bsr region
	move.w RGN_BBOX + 2(a0),d4
	move.l W_STRUC_RGN(a2),a0
	bsr region
	sub.w RGN_BBOX + 2(a0),d4
	move.w d4,d0
	rts

| a0: the region whose handle is a0 (with 24-bit addressing the flags of the master pointer are cleared)
region:
	move.l (a0),d0
	and.l #0x00FFFFFF,d0
	move.l d0,a0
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
rect_a:		.word 120, 40, 240, 300		| top, left, bottom, right
rect_c:		.word 280, 40, 400, 300
title:		.byte 1
	.ascii "W"
result_name:	.byte 15
	.ascii "WDSTORE1.result"
