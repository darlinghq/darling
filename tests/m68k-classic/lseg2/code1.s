| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the segment-loading fixture: main. Opens a window of 2000 by 1500 pixels (a window that fills a large display; its
| 1-bit pixels are 375000 bytes), then calls the routine of each of the segments 2 to 7 through the jump table, so that _LoadSeg loads
| them one after the other, adds up what they return and writes the 32-byte result record to the file "LSG2.result" in the default
| directory. Then _ExitToShell.
	.include "lseg2.inc"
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
	.word _InitCursor

	| NewWindow(NIL, bounds, title, visible, documentProc, frontmost, no go-away, 0)
	clr.l -(sp)			| the result
	clr.l -(sp)			| wStorage
	pea win_bounds(pc)
	pea win_title(pc)
	move.w #0x0100,-(sp)		| visible = TRUE (a Boolean is the high byte of its word)
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)			| no go-away box
	clr.l -(sp)			| refCon
	.word _NewWindow
	move.l (sp)+,G_WINDOW(a5)
	beq 2f
	move.w #1,G_RECORD + R_WINDOW(a5)
2:
	| another resource file becomes the current one: the segments are still those of the application's own file
	clr.w -(sp)
	pea data_name(pc)
	.word _OpenResFile
	addq.l #2,sp
	| the routines of segments 2 to 7 through the jump table: each call loads its segment
	moveq #1,d2
3:	move.l d2,d0
	lsl.l #3,d0
	lea JT_OFFSET + 2(a5),a0
	jsr (a0,d0.l)
	move.w d2,d1
	addq.w #1,d1			| the segment's number
	cmp.w d1,d0
	bne 4f
	add.w d0,G_RECORD + R_SUM(a5)
	addq.w #1,G_RECORD + R_LOADED(a5)
4:	addq.w #1,d2
	cmp.w #SEGMENTS,d2
	ble 3b
	move.w #1,G_RECORD + R_RETURNED(a5)

	| the result file
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
finish:
	.word _ExitToShell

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
win_bounds:	.word 40, 10, 1540, 2010	| top, left, bottom, right
data_name:	.byte 5
	.ascii "data1"
	.even
win_title:	.byte 5
	.ascii "Large"
result_name:	.byte 11
	.ascii "LSG2.result"
