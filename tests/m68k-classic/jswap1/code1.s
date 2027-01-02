| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the jswap1 fixture: main. Calls FMSwapFont through the JSwapFont vector in low memory and through the trap,
| writes what they answered to the file JSWAP1.result in the default directory, then _ExitToShell.
	.include "jswap1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| the request: the system font (family 0), 12 points, plain, no bitmaps, device 0, scale 1/1
	lea G_INREC(a5),a0
	clr.w (a0)+
	move.w #12,(a0)+
	clr.w (a0)+			| face 0 and needBits FALSE
	clr.w (a0)+			| device
	move.l #0x00010001,(a0)+	| numer (v, h)
	move.l #0x00010001,(a0)+	| denom
	move.l JSwapFont,G_RECORD + R_VECTOR(a5)
	| through the vector: a Pascal function of one pointer, result space first
	move.l JSwapFont,a0
	clr.l -(sp)
	pea G_INREC(a5)
	jsr (a0)
	move.l (sp)+,a0
	lea G_RECORD + R_OUT_VEC(a5),a1
	moveq #26 / 2 - 1,d0
1:	move.w (a0)+,(a1)+
	dbra d0,1b
	| through the trap
	clr.l -(sp)
	pea G_INREC(a5)
	.word _FMSwapFont
	move.l (sp)+,a0
	lea G_RECORD + R_OUT_TRAP(a5),a1
	moveq #26 / 2 - 1,d0
1:	move.w (a0)+,(a1)+
	dbra d0,1b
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

result_name:	.byte 13
	.ascii "JSWAP1.result"
