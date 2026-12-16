| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixconv1 fixture: main. Calls _FlushCodeCache with values in D2 and A2. Writes the 36-byte result record to the file "FIXCONV1.result" in the default
| directory, then _ExitToShell.
	.include "fixconv1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	move.l sp,d5
	pea G_EXT(a5)
	move.l #0x00018000,-(sp)
	.word _Fix2X
	sub.l sp,d5
	move.l d5,G_RECORD + R_STACK(a5)
	addq.l #4,sp		| the result address stays on the stack for the caller to pop
	lea G_RECORD + R_ONE_HALF(a5),a1
	lea G_EXT(a5),a0
	moveq #9,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	clr.l -(sp)
	pea G_EXT(a5)
	.word _X2Fix
	move.l (sp)+,G_RECORD + R_FIX_BACK(a5)
	pea G_EXT(a5)
	move.l #-65536,-(sp)
	.word _Fix2X
	addq.l #4,sp
	lea G_RECORD + R_NEG(a5),a1
	lea G_EXT(a5),a0
	moveq #9,d0
2:	move.b (a0)+,(a1)+
	dbra d0,2b
	pea G_EXT(a5)
	move.l #0x20000000,-(sp)
	.word _Frac2X
	addq.l #4,sp
	clr.l -(sp)
	pea G_EXT(a5)
	.word _X2Frac
	move.l (sp)+,G_RECORD + R_FRAC_BACK(a5)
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

result_name:	.byte 15
	.ascii "FIXCONV1.result"
