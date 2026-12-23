| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the grow icon clipping fixture growclip1, a black and white application of the classic screen. Inside Macintosh volume I
| (DrawGrowIcon) and the Window Manager documentation: DrawGrowIcon draws the size box and the lines marking the scroll bar areas in the
| window's port; a program that wants the size box alone sets the port's clip region to the 15 by 15 pixel rectangle at the bottom right.
| The window is a documentProc window, 260 wide and 200 tall. The program erases it, clips to the size box, draws the grow icon, opens the
| clip and reads pixels: [0] on the right line (244,10) and [1] on the bottom line (10,184) must be white, [2] the corner of the small
| square inside the box (248,188) black. It draws the icon again with the whole port as clip: [3] and [4], the two line pixels, are black.
	.include "growclip1.inc"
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
	clr.l -(sp)			| the result
	clr.l -(sp)			| storage: the Window Manager's own
	pea rect_window(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc, which has a size box
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,a3
	move.l a3,-(sp)
	.word _SetPort
	pea rect_port(pc)
	.word _EraseRect

	pea rect_box(pc)
	.word _ClipRect
	move.l a3,-(sp)
	.word _DrawGrowIcon
	move.l PORT_CLIPRGN(a3),a0
	move.l (a0),a0			| the region: rgnSize, then rgnBBox
	lea rect_box(pc),a1
	move.l 2(a0),d0
	cmp.l (a1)+,d0
	bne 1f
	move.l 6(a0),d0
	cmp.l (a1),d0
	bne 1f
	move.b #1,G_RECORD + R_CLIPKEPT(a5)
1:	pea rect_port(pc)
	.word _ClipRect

	lea G_RECORD + R_PIXELS(a5),a2
	move.w #244,d3
	move.w #10,d4
	bsr pixel
	move.w #10,d3
	move.w #184,d4
	bsr pixel
	move.w #248,d3
	move.w #188,d4
	bsr pixel

	move.l a3,-(sp)
	.word _DrawGrowIcon
	move.w #244,d3
	move.w #10,d4
	bsr pixel
	move.w #10,d3
	move.w #184,d4
	bsr pixel

	move.w #1,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| appends to (a2)+ whether the pixel at h d3, v d4 of the port is black
pixel:
	clr.w -(sp)
	move.w d3,-(sp)
	move.w d4,-(sp)
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0
	and.b #1,d0
	move.b d0,(a2)+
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
rect_window:	.word 60, 40, 260, 300		| top, left, bottom, right (global)
rect_port:	.word 0, 0, 200, 260
rect_box:	.word 185, 245, 200, 260
title:		.byte 9
	.ascii "growclip1"
	.even
result_name:	.byte 11
	.ascii "GIC1.result"
