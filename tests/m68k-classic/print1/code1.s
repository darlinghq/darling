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
file_name:	.byte 8
	.ascii "PRT1.pdf"
	.even
result_name:	.byte 11
	.ascii "PRT1.result"
