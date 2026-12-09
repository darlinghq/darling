| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the region-handle fixture: a region handle whose master pointer's flag byte the application sets and clears itself
| (BSET and BCLR on the high byte, as 24-bit applications lock a handle), and the QuickDraw traps that take the handle while the
| flag is set: RectRgn, PaintRgn into a BitMap of the application's own, OffsetRgn. The region's header is read through the handle.
	.include "rgn1.inc"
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

	| the region: NewRgn, then RectRgn (top 4, left 8, bottom 20, right 40)
	clr.l -(sp)
	.word _NewRgn
	move.l (sp)+,G_RGN(a5)
	beq done
	bset #0,G_RECORD + R_FLAGS + 1(a5)
	move.l G_RGN(a5),-(sp)
	pea rect(pc)
	.word _RectRgn
	move.l G_RGN(a5),a0
	move.l (a0),a1
	move.w (a1),G_RECORD + R_SIZE(a5)
	move.l 2(a1),G_RECORD + R_BBOX(a5)
	move.l 6(a1),G_RECORD + R_BBOX + 4(a5)

	| lock it by hand: the flag byte of the master pointer
	move.l G_RGN(a5),a0
	bset #7,(a0)
	move.l G_RGN(a5),a0
	.word _HGetState			| register-based: A0 the handle, D0 the state byte
	move.b d0,G_RECORD + R_STATE + 1(a5)
	move.l G_RGN(a5),-(sp)
	.word _PaintRgn
	move.l G_RGN(a5),a0
	btst #7,(a0)
	beq 3f
	bset #1,G_RECORD + R_FLAGS + 1(a5)
3:	lea G_BUF(a5),a0
	move.l 4 * BUF_ROWBYTES(a0),G_RECORD + R_ROW4(a5)
	move.l 3 * BUF_ROWBYTES(a0),G_RECORD + R_ROW3(a5)

	| unlock it by hand, move it by (16, 2) and paint it again
	move.l G_RGN(a5),a0
	bclr #7,(a0)
	btst #7,(a0)
	bne 4f
	bset #2,G_RECORD + R_FLAGS + 1(a5)
4:	move.l G_RGN(a5),-(sp)
	move.w #16,-(sp)
	move.w #2,-(sp)
	.word _OffsetRgn
	move.l G_RGN(a5),a0
	move.l (a0),a1
	move.l 2(a1),G_RECORD + R_BBOX2(a5)
	move.l 6(a1),G_RECORD + R_BBOX2 + 4(a5)
	move.l G_RGN(a5),-(sp)
	.word _PaintRgn
	lea G_BUF(a5),a0
	move.l 6 * BUF_ROWBYTES(a0),G_RECORD + R_ROW6A(a5)
	move.l 6 * BUF_ROWBYTES + 4(a0),G_RECORD + R_ROW6B(a5)

	| dispose of it with the flag set
	move.l G_RGN(a5),a0
	bset #7,(a0)
	move.l G_RGN(a5),-(sp)
	.word _DisposeRgn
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
rect:		.word 4, 8, 20, 40		| top, left, bottom, right
result_name:	.byte 11
	.ascii "RGN1.result"
