| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the record-handle fixture: a PicHandle (OpenPicture, ClosePicture) and a TEHandle (TENew, TESetText) whose master pointer's flag byte
| the application sets itself (BSET on the high byte, as 24-bit applications lock a handle), and the traps that take them while the flag is set:
| DrawPicture into a BitMap of the application's own, TEGetText, KillPicture, TEDispose. The records are read through the handles.
	.include "rec1.inc"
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

	| a GrafPort of our own that draws into a 1-bit image of 64 x 32 pixels
	lea G_BUF(a5),a0
	moveq #BUF_ROWS * BUF_ROWBYTES / 4 - 1,d0
2:	clr.l (a0)+
	dbra d0,2b
	lea G_BITS(a5),a0
	lea G_BUF(a5),a1
	move.l a1,(a0)
	move.w #BUF_ROWBYTES,4(a0)
	clr.w 6(a0)
	clr.w 8(a0)
	move.w #BUF_ROWS,10(a0)
	move.w #64,12(a0)
	pea G_PORT(a5)
	.word _OpenPort
	pea G_BITS(a5)
	.word _SetPortBits
	lea G_PORT(a5),a0
	clr.w 16(a0)
	clr.w 18(a0)
	move.w #BUF_ROWS,20(a0)
	move.w #64,22(a0)

	| a picture of a 16 x 16 black square
	clr.l -(sp)
	pea frame(pc)
	.word _OpenPicture
	move.l (sp)+,G_PIC(a5)
	beq done
	bset #0,G_RECORD + R_FLAGS + 1(a5)
	pea frame(pc)
	.word _PaintRect
	.word _ClosePicture

	| set the lock bit by hand, read picSize and picFrame through the handle and GetHandleSize
	move.l G_PIC(a5),a0
	bset #7,(a0)
	move.l G_PIC(a5),a0
	move.l (a0),a1
	move.w (a1),G_RECORD + R_PICSIZE(a5)
	move.l 2(a1),G_RECORD + R_PICFRAME(a5)
	move.l 6(a1),G_RECORD + R_PICFRAME + 4(a5)
	move.l G_PIC(a5),a0
	.word _GetHandleSize			| register-based: A0 the handle, D0 the size
	move.l d0,G_RECORD + R_PICBYTES(a5)

	| play it into the rectangle (0, 32, 16, 48) of the image with the bit set
	move.l G_PIC(a5),-(sp)
	pea picdst(pc)
	.word _DrawPicture
	move.l G_PIC(a5),a0
	btst #7,(a0)
	beq 3f
	bset #1,G_RECORD + R_FLAGS + 1(a5)
3:	lea G_BUF(a5),a0
	move.l 4(a0),G_RECORD + R_ROW0(a5)

	| a TextEdit record with the text "Hello"
	clr.l -(sp)
	pea terect(pc)
	pea terect(pc)
	.word _TENew
	move.l (sp)+,G_TE(a5)
	beq 9f
	bset #2,G_RECORD + R_FLAGS + 1(a5)
	move.l G_TE(a5),a0
	bset #7,(a0)
	pea hello(pc)
	move.l #5,-(sp)
	move.l G_TE(a5),-(sp)
	.word _TESetText
	move.l G_TE(a5),a0
	btst #7,(a0)
	beq 4f
	bset #3,G_RECORD + R_FLAGS + 1(a5)
4:	move.l G_TE(a5),a0
	move.l (a0),a1
	move.w TE_LENGTH(a1),G_RECORD + R_TELEN(a5)
	move.l TE_HTEXT(a1),a2			| the text handle
	move.l (a2),a3
	move.l (a3),G_RECORD + R_TETEXT(a5)
	move.l a2,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_TEBYTES(a5)

	| TEGetText gives the text handle; with the bit set on it
	move.l a2,d3
	move.l d3,a0
	bset #7,(a0)
	clr.l -(sp)
	move.l G_TE(a5),-(sp)
	.word _TEGetText
	move.l (sp)+,d0
	cmp.l d3,d0
	bne 5f
	bset #4,G_RECORD + R_FLAGS + 1(a5)
5:	move.l d3,a0
	btst #7,(a0)
	beq 6f
	bset #5,G_RECORD + R_FLAGS + 1(a5)
6:	move.l d3,a0
	bclr #7,(a0)

	| dispose of both with the bit set
	move.l G_TE(a5),a0
	bset #7,(a0)
	move.l G_TE(a5),-(sp)
	.word _TEDispose
9:	move.l G_PIC(a5),a0
	bset #7,(a0)
	move.l G_PIC(a5),-(sp)
	.word _KillPicture
done:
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
frame:		.word 0, 0, 16, 16		| top, left, bottom, right
picdst:		.word 0, 32, 16, 48
terect:		.word 0, 0, 32, 64
hello:		.ascii "Hello"
	.even
result_name:	.byte 11
	.ascii "REC1.result"
