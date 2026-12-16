| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the bitmap font fixture font1, a 24-bit application with a FONT resource of its own (family 200, size 9; glyphs A, B and C
| of ours, 3 pixels wide; C is narrower and offset by one pixel). It selects the font with TextFont and TextSize, draws characters into a window
| and reads the pixels with GetCPixel, measures text, and writes the result record to the file "FONT1.result".
	.include "font1.inc"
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
	clr.l -(sp)
	clr.l -(sp)			| in the application's heap
	pea rect_w(pc)
	pea title_w(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,d4
	move.l d4,-(sp)
	.word _SetPort
	pea rect_all(pc)
	.word _EraseRect

	move.w #FONT_FAMILY,-(sp)
	.word _TextFont
	move.w #FONT_SIZE,-(sp)
	.word _TextSize

	| 'A' from (20, 30)
	move.w #2,G_RECORD + R_STAGE(a5)
	move.w #20,-(sp)
	move.w #30,-(sp)
	.word _MoveTo
	move.w #'A',-(sp)
	.word _DrawChar
	pea G_PEN(a5)
	.word _GetPen
	move.w G_PEN + 2(a5),G_RECORD + R_PENAFTER(a5)
	moveq #20,d2			| left
	moveq #27,d3			| top
	moveq #3,d5			| width
	moveq #4,d6			| height
	bsr read_box
	move.l d0,G_RECORD + R_GLYPHA(a5)

	| 'C' (width 2, offset 1) from (24, 30): the pixel (24, 27) stays white, the image is at 25 and 26
	move.w #3,G_RECORD + R_STAGE(a5)
	move.w #'C',-(sp)
	.word _DrawChar
	moveq #25,d2
	moveq #27,d3
	moveq #2,d5
	moveq #4,d6
	bsr read_box
	move.l d0,G_RECORD + R_GLYPHC(a5)
	moveq #24,d2
	moveq #27,d3
	moveq #1,d5
	moveq #1,d6
	bsr read_box
	lsl.l #8,d0
	lsl.l #8,d0
	lsl.l #8,d0
	or.l d0,G_RECORD + R_GLYPHC(a5)

	| measurements
	move.w #4,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea abc(pc)
	.word _StringWidth
	move.w (sp)+,G_RECORD + R_STRWIDTH(a5)
	clr.w -(sp)
	move.w #'C',-(sp)
	.word _CharWidth
	move.w (sp)+,G_RECORD + R_CHARWIDTH(a5)
	pea G_FONTINFO(a5)
	.word _GetFontInfo
	move.w G_FONTINFO(a5),G_RECORD + R_ASCENT(a5)
	move.w G_FONTINFO + 2(a5),G_RECORD + R_DESCENT(a5)
	move.w G_FONTINFO + 4(a5),G_RECORD + R_WIDMAX(a5)
	move.w G_FONTINFO + 6(a5),G_RECORD + R_LEADING(a5)
	clr.w -(sp)
	pea cab(pc)
	move.w #0,-(sp)
	move.w #3,-(sp)
	.word _TextWidth
	move.w (sp)+,G_RECORD + R_TEXTWIDTH(a5)

	| 'Z' is not in the font: its missing glyph, from (60, 30)
	move.w #5,G_RECORD + R_STAGE(a5)
	move.w #60,-(sp)
	move.w #30,-(sp)
	.word _MoveTo
	move.w #'Z',-(sp)
	.word _DrawChar
	pea G_PEN(a5)
	.word _GetPen
	move.w G_PEN + 2(a5),G_RECORD + R_PENMISS(a5)
	moveq #60,d2
	moveq #27,d3
	moveq #3,d5
	moveq #4,d6
	bsr read_box
	move.l d0,G_RECORD + R_MISSING(a5)

	| srcCopy over black: the background of the glyph is painted
	move.w #6,G_RECORD + R_STAGE(a5)
	pea rect_black(pc)
	.word _PaintRect
	clr.w -(sp)			| srcCopy
	.word _TextMode
	move.w #41,-(sp)
	move.w #30,-(sp)
	.word _MoveTo
	move.w #'A',-(sp)
	.word _DrawChar
	moveq #41,d2
	moveq #27,d3
	moveq #2,d5
	moveq #1,d6
	bsr read_box			| (41,27) then (42,27)
	move.w d0,G_RECORD + R_COPY(a5)
	move.w #7,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| d2 = left, d3 = top, d5 = width, d6 = height: d0 = the pixels with GetPixel, one bit each, row by row, the first the most significant of the
| bits used; 1 = black
read_box:
	moveq #0,d0
	move.w d6,d1
	subq.w #1,d1
	move.w d2,a2			| left
	move.w d3,a3			| top
	move.w d1,-(sp)			| rows left
rb_row:
	move.w d5,d1
	subq.w #1,d1
	move.w a2,d4			| h
rb_col:
	movem.l d0-d1,-(sp)
	move.w d4,-(sp)
	move.w a3,-(sp)
	pea G_RGB(a5)
	.word _GetCPixel
	moveq #0,d7
	cmp.w #0x8000,G_RGB(a5)		| black when the red component is below half
	bcc.s 1f
	moveq #1,d7
1:	movem.l (sp)+,d0-d1
	lsl.l #1,d0
	or.l d7,d0
	addq.w #1,d4
	dbra d1,rb_col
	addq.w #1,a3
	subq.w #1,(sp)
	bpl rb_row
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
rect_w:		.word 50, 50, 150, 250		| top, left, bottom, right (global)
rect_all:	.word 0, 0, 100, 200		| the port, local
rect_black:	.word 20, 40, 40, 60		| local
title_w:	.byte 4
	.ascii "font"
abc:		.byte 3
	.ascii "ABC"
cab:		.byte 3
	.ascii "CAB"
	.even
result_name:	.byte 12
	.ascii "FONT1.result"
