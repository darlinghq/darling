| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Printing Manager fixture: asks whether _PrGlue is a trap, then prints a two-page document the way Inside Macintosh volume II
| shows: PrOpen, PrintDefault, PrValidate, PrOpenDoc, PrOpenPage, drawing in the printing port, PrClosePage, PrCloseDoc, PrClose, and keeps
| PrError after each call. The job names the file PRT1.pdf. The result record goes to the file "PRT1.result".
	.include "print1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| is _PrGlue a trap? its address differs from _Unimplemented's
	move.l #0xA89F,d0
	.word _GetTrapAddress
	move.l a0,a1
	move.l #0xA8FD,d0
	.word _GetTrapAddress
	cmp.l a1,a0
	beq 2f
	move.w #1,G_RECORD + R_TRAP(a5)
2:
	| PrOpen
	move.l #SEL_PrOpen,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_OPEN(a5)

	| the THPrint: 120 bytes, cleared
	move.l #120,d0
	.word _NewHandleClear
	move.l a0,G_HPRINT(a5)

	| PrintDefault(hPrint)
	move.l G_HPRINT(a5),-(sp)
	move.l #SEL_PrintDefault,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_DEFAULT(a5)
	move.l G_HPRINT(a5),a0
	move.l (a0),a0
	lea G_RECORD + R_RECORD(a5),a1
	moveq #120 / 4 - 1,d0
3:	move.l (a0)+,(a1)+
	dbra d0,3b

	| PrValidate(hPrint): a record that PrintDefault made is valid
	clr.w -(sp)
	move.l G_HPRINT(a5),-(sp)
	move.l #SEL_PrValidate,-(sp)
	.word _PrGlue
	move.w (sp)+,G_RECORD + R_VALID(a5)
	bsr get_error
	move.w d0,G_RECORD + R_ERR_VALID(a5)

	| a record with no copies is put right, and reported as changed
	move.l G_HPRINT(a5),a0
	move.l (a0),a0
	clr.w 66(a0)
	clr.w -(sp)
	move.l G_HPRINT(a5),-(sp)
	move.l #SEL_PrValidate,-(sp)
	.word _PrGlue
	move.w (sp)+,G_RECORD + R_VALID2(a5)
	move.l G_HPRINT(a5),a0
	move.l (a0),a0
	move.w 66(a0),G_RECORD + R_COPIES2(a5)

	| the job names the file of the document
	move.l G_HPRINT(a5),a0
	move.l (a0),a0
	lea file_name(pc),a1
	move.l a1,TP_JOB_FILENAME(a0)
	move.b #1,68(a0)			| bJDocLoop: a spool loop, whose spool file the name is

	| a page with no document is an error
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenPage,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_NODOC(a5)

	| PrOpenDoc(hPrint, NIL, NIL)
	clr.l -(sp)
	move.l G_HPRINT(a5),-(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenDoc,-(sp)
	.word _PrGlue
	move.l (sp)+,G_PORT(a5)
	tst.l G_PORT(a5)
	beq 4f
	move.w #1,G_RECORD + R_PORT(a5)
4:	bsr get_error
	move.w d0,G_RECORD + R_ERR_OPENDOC(a5)
	tst.l G_PORT(a5)
	beq done

	| page 1: PrOpenPage, two filled rectangles (100 by 50 and 70 by 30 pixels)
	move.l G_PORT(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenPage,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_OPENPAGE(a5)
	pea rect1(pc)
	.word _PaintRect
	pea rect3(pc)			| below the 342 lines of a small screen: the port is the page
	.word _PaintRect
	move.l G_PORT(a5),-(sp)
	move.l #SEL_PrClosePage,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_CLOSEPAGE(a5)

	| page 2: the frame of a rectangle of 200 by 100 pixels
	move.l G_PORT(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenPage,-(sp)
	.word _PrGlue
	pea rect2(pc)
	.word _FrameRect
	move.l G_PORT(a5),-(sp)
	move.l #SEL_PrClosePage,-(sp)
	.word _PrGlue

	| page 3: a vertical line and a BitMap of 592 by 16 pixels (rowBytes 74, which is not a multiple of 4: each row has one bit set at the column of its row number mod 8, the
	| first row is all black) copied to the page at (100, 0) as the page is, a band of 576 pixels, which makes the position of every pixel known
	move.l G_PORT(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenPage,-(sp)
	.word _PrGlue
	move.w #300,-(sp)
	move.w #50,-(sp)
	.word _MoveTo
	move.w #300,-(sp)
	move.w #150,-(sp)
	.word _LineTo
	lea G_PIXELS(a5),a0
	moveq #0,d1
1:	lea (a0),a1
	moveq #36,d2
3:	clr.w (a1)+
	dbra d2,3b			| the 74 bytes of the row
	move.w d1,d0
	and.w #7,d0
	move.b #0x80,d3
	lsr.b d0,d3
	move.b d3,(a0)
	tst.w d1
	bne 2f
	lea (a0),a1
	moveq #36,d2
4:	move.w #-1,(a1)+
	dbra d2,4b
2:	add.w #74,a0
	addq.w #1,d1
	cmp.w #16,d1
	blt 1b
	lea G_PIXELS(a5),a0
	move.l a0,G_BITMAP(a5)
	move.w #74,G_BITMAP + 4(a5)
	clr.w G_BITMAP + 6(a5)
	clr.w G_BITMAP + 8(a5)
	move.w #16,G_BITMAP + 10(a5)
	move.w #592,G_BITMAP + 12(a5)
	pea G_BITMAP(a5)
	move.l G_PORT(a5),a0
	lea 2(a0),a0			| the portBits of the printing port
	move.l a0,-(sp)
	pea rect_src(pc)
	pea rect_dst(pc)
	move.w #1,-(sp)			| srcOr
	clr.l -(sp)
	.word _CopyBits
	move.l G_PORT(a5),-(sp)
	move.l #SEL_PrClosePage,-(sp)
	.word _PrGlue

	| page 4: the same BitMap, its bounds at (50, 60) so that the source rectangle is in those coordinates, copied to (100, 200), and stretched to twice
	| the size at (140, 200)
	move.l G_PORT(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenPage,-(sp)
	.word _PrGlue
	move.w #50,G_BITMAP + 6(a5)
	move.w #60,G_BITMAP + 8(a5)
	move.w #66,G_BITMAP + 10(a5)
	move.w #652,G_BITMAP + 12(a5)
	pea G_BITMAP(a5)
	move.l G_PORT(a5),a0
	lea 2(a0),a0
	move.l a0,-(sp)
	pea rect_src2(pc)
	pea rect_dst(pc)
	move.w #1,-(sp)
	clr.l -(sp)
	.word _CopyBits
	pea G_BITMAP(a5)
	move.l G_PORT(a5),a0
	lea 2(a0),a0
	move.l a0,-(sp)
	pea rect_src3(pc)
	pea rect_dst2(pc)
	move.w #1,-(sp)
	clr.l -(sp)
	.word _CopyBits
	move.l G_PORT(a5),-(sp)
	move.l #SEL_PrClosePage,-(sp)
	.word _PrGlue

	| page 5: a BitMap of 592 by 720 pixels (rowBytes 74) with a vertical line at column 100 and a diagonal, copied to the page in 24 bands of 30
	| rows with srcOr, one CopyBits for each
	move.l G_PORT(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_PrOpenPage,-(sp)
	.word _PrGlue
	move.l #720 * 74,d0
	.word _NewHandleClear
	move.l a0,d0
	beq 9f
	move.l (a0),a2			| the pixels
	move.l a2,G_BITMAP(a5)
	move.w #74,G_BITMAP + 4(a5)
	clr.w G_BITMAP + 6(a5)
	clr.w G_BITMAP + 8(a5)
	move.w #720,G_BITMAP + 10(a5)
	move.w #592,G_BITMAP + 12(a5)
	moveq #0,d1
	lea (a2),a0
5:	or.b #0x08,12(a0)		| column 100: byte 12, bit 4
	cmp.w #576,d1
	bge 6f
	move.w d1,d0
	lsr.w #3,d0
	move.w d1,d2
	and.w #7,d2
	move.b #0x80,d3
	lsr.b d2,d3
	or.b d3,0(a0,d0.w)		| column d1 on row d1
6:	add.w #74,a0
	addq.w #1,d1
	cmp.w #720,d1
	blt 5b
	moveq #0,d4			| the first row of the band
7:	lea band(pc),a0
	move.w d4,(a0)
	clr.w 2(a0)
	move.w d4,d0
	add.w #30,d0
	move.w d0,4(a0)
	move.w #576,6(a0)
	pea G_BITMAP(a5)
	move.l G_PORT(a5),a1
	lea 2(a1),a1
	move.l a1,-(sp)
	move.l a0,-(sp)
	move.l a0,-(sp)
	move.w #1,-(sp)
	clr.l -(sp)
	.word _CopyBits
	add.w #30,d4
	cmp.w #720,d4
	blt 7b
9:	move.l G_PORT(a5),-(sp)
	move.l #SEL_PrClosePage,-(sp)
	.word _PrGlue

	| PrCloseDoc(port), PrClose
	move.l G_PORT(a5),-(sp)
	move.l #SEL_PrCloseDoc,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_CLOSEDOC(a5)
done:
	move.l #SEL_PrClose,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_CLOSE(a5)

	| PrSetError(-5), PrError
	move.w #-5,-(sp)
	move.l #SEL_PrSetError,-(sp)
	.word _PrGlue
	bsr get_error
	move.w d0,G_RECORD + R_ERR_SET(a5)
	move.w #0,-(sp)
	move.l #SEL_PrSetError,-(sp)
	.word _PrGlue

	bsr write_result
	.word _ExitToShell

| the result of PrError in d0.w
get_error:
	clr.w -(sp)
	move.l #SEL_PrError,-(sp)
	.word _PrGlue
	move.w (sp)+,d0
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
rect1:		.word 10, 10, 60, 110
rect2:		.word 20, 20, 120, 220
rect3:		.word 600, 500, 630, 570
band:		.word 0, 0, 0, 0
rect_src:	.word 0, 0, 16, 576
rect_dst:	.word 100, 0, 116, 576
rect_src2:	.word 50, 60, 66, 636
rect_src3:	.word 50, 60, 66, 348
rect_dst2:	.word 140, 0, 172, 576
file_name:	.byte 8
	.ascii "PRT1.pdf"
	.even
result_name:	.byte 11
	.ascii "PRT1.result"
