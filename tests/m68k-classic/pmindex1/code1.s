| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the port pixel value fixture pmindex1. In a color port fgColor and bkColor hold pixel values (Inside Macintosh: Imaging With
| QuickDraw, "The CGrafPort Record"), and programs read them: here the program asks for each entry of an animated palette with PmForeColor, takes
| the pixel value from fgColor into a table, stores pixels of those values into an offscreen image of its own and copies it to the window. A
| GrafPort keeps color numbers in the same fields. What it finds goes to the file "PMINDEX1.result".
	.include "pmindex1.inc"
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
	move.w #1,G_RECORD + R_STAGE(a5)

	| a palette of 16 animated entries with the colors of the standard table of 16, on a window of its own
	clr.l -(sp)
	move.w #4,-(sp)
	.word _GetCTable
	move.l (sp)+,d3
	clr.l -(sp)
	move.w #ENTRIES,-(sp)
	move.l d3,-(sp)
	move.w #PM_ANIMATED,-(sp)
	clr.w -(sp)
	.word _NewPalette
	move.l (sp)+,G_PALETTE(a5)

	lea G_RECT(a5),a0
	move.l #(60 << 16) + 100,(a0)+
	move.l #(160 << 16) + 420,(a0)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,G_WINDOW(a5)
	move.l G_WINDOW(a5),-(sp)
	move.l G_PALETTE(a5),-(sp)
	move.w #0x0100,-(sp)
	.word _SetPalette
	move.l G_WINDOW(a5),-(sp)
	.word _ActivatePalette
	move.l G_WINDOW(a5),-(sp)
	.word _SetPort
	move.l G_WINDOW(a5),a3
	move.l PORT_PIXMAP(a3),a0
	move.l (a0),a0
	move.w PM_PIXELSIZE(a0),d6		| d6: the depth
	move.w d6,G_RECORD + R_DEPTH(a5)
	move.w #2,G_RECORD + R_STAGE(a5)

	| the fields after the calls that set a color
	lea G_RGB(a5),a0
	move.l #0xCCCC3333,(a0)+
	move.w #0x0000,(a0)
	pea G_RGB(a5)
	.word _RGBForeColor
	move.l PORT_FGCOLOR(a3),G_RECORD + R_RGB_FG(a5)
	clr.l -(sp)
	pea G_RGB(a5)
	.word _Color2Index
	move.l (sp)+,G_RECORD + R_RGB_FG_INDEX(a5)
	lea G_RGB(a5),a0
	move.l #0x00009999,(a0)+
	move.w #0x3333,(a0)
	pea G_RGB(a5)
	.word _RGBBackColor
	move.l PORT_BKCOLOR(a3),G_RECORD + R_RGB_BK(a5)
	clr.l -(sp)
	pea G_RGB(a5)
	.word _Color2Index
	move.l (sp)+,G_RECORD + R_RGB_BK_INDEX(a5)
	move.l #33,-(sp)
	.word _ForeColor
	move.l PORT_FGCOLOR(a3),G_RECORD + R_BLACK(a5)
	move.l #30,-(sp)
	.word _BackColor
	move.l PORT_BKCOLOR(a3),G_RECORD + R_WHITE(a5)
	move.w #5,-(sp)
	.word _PmBackColor
	move.l PORT_BKCOLOR(a3),G_RECORD + R_PM_BK(a5)

	| the table: the pixel value of each entry, read from the port
	moveq #0,d3
2:	move.w d3,-(sp)
	.word _PmForeColor
	move.w d3,d0
	lsl.w #2,d0
	lea G_RECORD + R_PM_FG(a5),a0
	move.l PORT_FGCOLOR(a3),0(a0,d0.w)
	addq.w #1,d3
	cmp.w #ENTRIES,d3
	blt 2b
	move.l #33,-(sp)
	.word _ForeColor
	move.l #30,-(sp)
	.word _BackColor
	move.w #3,G_RECORD + R_STAGE(a5)

	| the offscreen image, of the window's depth and colors: a swatch for each entry, stored through the table
	lea G_RECT(a5),a0
	clr.l (a0)+
	move.l #(SWATCH << 16) + SWATCH * ENTRIES,(a0)
	subq.l #2,sp
	pea G_GW(a5)
	clr.w -(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_NEWGWORLD,d0
	.word _QDExtensions
	tst.w (sp)+
	bne 9f
	clr.l -(sp)
	move.l G_GW(a5),-(sp)
	move.l #SEL_GETGWORLDPIXMAP,d0
	.word _QDExtensions
	move.l (sp)+,a4
	subq.l #2,sp
	move.l a4,-(sp)
	move.l #SEL_LOCKPIXELS,d0
	.word _QDExtensions
	addq.l #2,sp
	move.l (a4),a0
	move.l PM_BASE(a0),a1			| a1: the row
	move.w PM_ROWBYTES(a0),d4
	and.w #0x3FFF,d4
	moveq #SWATCH - 1,d7
3:	move.l a1,a2
	moveq #0,d3
4:	move.w d3,d0
	lsl.w #2,d0
	lea G_RECORD + R_PM_FG(a5),a0
	move.b 3(a0,d0.w),d1			| the low byte of the pixel value
	moveq #SWATCH - 1,d2
	cmp.w #8,d6
	beq 5f
	move.b d1,d0
	lsl.b #4,d0
	and.b #0x0F,d1
	or.b d0,d1
	moveq #SWATCH / 2 - 1,d2
5:	move.b d1,(a2)+
	dbra d2,5b
	addq.w #1,d3
	cmp.w #ENTRIES,d3
	blt 4b
	add.w d4,a1
	dbra d7,3b

	move.l G_GW(a5),a0
	pea PORT_PIXMAP(a0)
	pea PORT_PIXMAP(a3)
	pea G_RECT(a5)
	pea G_RECT(a5)
	clr.w -(sp)				| srcCopy
	clr.l -(sp)
	.word _CopyBits
	move.w #4,G_RECORD + R_STAGE(a5)

	| a byte of each swatch in the window, at its row SWATCH / 2
	move.l PORT_PIXMAP(a3),a0
	move.l (a0),a0
	move.l PM_BASE(a0),a1
	move.w PM_ROWBYTES(a0),d4
	and.w #0x3FFF,d4
	moveq #SWATCH / 2,d0
	sub.w PM_BOUNDS(a0),d0			| the row in the pixel map
	mulu.w d4,d0
	add.l d0,a1
	move.w PM_BOUNDS + 2(a0),d5
	neg.w d5				| d5: the column of the window's left edge
	moveq #0,d3
6:	move.w d3,d0
	mulu.w #SWATCH,d0
	add.w d5,d0
	mulu.w d6,d0
	lsr.l #3,d0
	move.b 0(a1,d0.l),d1
	lea G_RECORD + R_SCREEN(a5),a0
	move.b d1,0(a0,d3.w)
	addq.w #1,d3
	cmp.w #ENTRIES,d3
	blt 6b

	| a GrafPort has color numbers in the same places
	pea G_PORT(a5)
	.word _OpenPort
	move.l G_PORT + PORT_FGCOLOR(a5),G_RECORD + R_GP_FG(a5)
	move.l G_PORT + PORT_BKCOLOR(a5),G_RECORD + R_GP_BK(a5)
	move.l #205,-(sp)
	.word _ForeColor
	move.l G_PORT + PORT_FGCOLOR(a5),G_RECORD + R_GP_RED(a5)
	pea G_PORT(a5)
	.word _ClosePort
	move.w #5,G_RECORD + R_STAGE(a5)
9:	bsr write_result
	.word _ExitToShell

	.even
title:	.byte 0, 0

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
result_name:	.byte 15
	.ascii "PMINDEX1.result"
