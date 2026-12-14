| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the lnew2 fixture: LNew (selector $0044 of _Pack0; Inside Macintosh: Macintosh Toolbox Essentials, List Manager) with rView and dataBounds as
| pointers to Rects, cSize a Point by value, theProc 0, a window, and drawIt, hasGrow, scrollHoriz and scrollVert as Booleans in stack words, in
| Pascal order. The list definition is the 'LDEF' resource 128, which the List Manager calls with lInitMsg when the list is made and lCloseMsg when it is disposed of. Writes "LDEF0.result".
	.include "ldef0.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_CALLS(a5)
	clr.w G_DONE(a5)
	clr.w G_MASK(a5)
	clr.w G_NOLDEF(a5)

	lea G_RECT(a5),a0			| the window: 40,40 to 240,240
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #240,(a0)+
	move.w #240,(a0)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	clr.w -(sp)
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,a3

	lea G_VIEW(a5),a0			| rView: 10,10 to 130,110 (top, left, bottom, right)
	move.w #10,(a0)+
	move.w #10,(a0)+
	move.w #130,(a0)+
	move.w #110,(a0)
	lea G_BOUNDS(a5),a0			| dataBounds: rows 0 to 0, columns 0 to 1 (top, left, bottom, right)
	clr.w (a0)+
	clr.w (a0)+
	clr.w (a0)+
	move.w #1,(a0)

	clr.l -(sp)				| the ListHandle
	pea G_VIEW(a5)
	pea G_BOUNDS(a5)
	move.l #0x00100064,-(sp)		| cSize: v 16, h 100
	move.w #128,-(sp)			| theProc: the LDEF resource 128
	move.l a3,-(sp)			| the window
	move.w #0x0100,-(sp)		| drawIt: true
	clr.w -(sp)			| hasGrow: false
	clr.w -(sp)			| scrollHoriz: false
	move.w #0x0100,-(sp)		| scrollVert: true
	move.w #LNEW,-(sp)
	.word _Pack0
	move.l (sp)+,a4
	move.l a4,G_RECORD + R_LIST(a5)
	move.l a4,d0
	beq 2f
	clr.w -(sp)				| LAddRow(1, 0, list): one row
	move.w #1,-(sp)
	clr.w -(sp)
	move.l a4,-(sp)
	move.w #LADDROW,-(sp)
	.word _Pack0
	addq.w #2,sp
	lea cellA(pc),a0			| LSetCell('A', 1, cell 0 0, list)
	move.l a0,-(sp)
	move.w #1,-(sp)
	clr.l -(sp)
	move.l a4,-(sp)
	move.w #LSETCELL,-(sp)
	.word _Pack0
	clr.l -(sp)				| LDraw(cell 0 0, list): lDrawMsg
	move.l a4,-(sp)
	move.w #LDRAW,-(sp)
	.word _Pack0
	move.w #0x0100,-(sp)			| LSetSelect(true, cell 0 0, list): lHiliteMsg
	clr.l -(sp)
	move.l a4,-(sp)
	move.w #LSETSELECT,-(sp)
	.word _Pack0
	move.l a4,-(sp)
	move.w #LDISPOSE,-(sp)
	.word _Pack0
2:	move.w G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.w G_DONE(a5),G_RECORD + R_DONE(a5)
	move.w G_MASK(a5),G_RECORD + R_MASK(a5)
	move.w G_NOLDEF(a5),G_RECORD + R_NOLDEF(a5)
	move.l a3,-(sp)
	.word _DisposeWindow
	bsr write_result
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
result_name:	.byte 12
	.ascii "LDEF0.result"

cellA:	.byte 0x41
	.even
title:	.byte 1
	.ascii "T"
	.even
