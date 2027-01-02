| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Copies a rectangle larger than the bounds of caller-owned BitMaps, whose allocated rows extend beyond those bounds: CopyBits clips it to the bounds.
	.include "copybounds1.inc"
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
	lea G_SOURCE(a5),a0
	moveq #7,d0
2:	move.l #-1,(a0)+
	dbra d0,2b
	lea G_DEST(a5),a0
	moveq #7,d0
3:	clr.l (a0)+
	dbra d0,3b
	lea G_SOURCE(a5),a0
	move.l a0,G_SOURCE_BITS(a5)
	move.w #2,G_SOURCE_BITS + 4(a5)
	lea G_DEST(a5),a0
	move.l a0,G_DEST_BITS(a5)
	move.w #2,G_DEST_BITS + 4(a5)
	clr.l G_SOURCE_BITS + 6(a5)
	move.l #0x00080008,G_SOURCE_BITS + 10(a5)
	clr.l G_DEST_BITS + 6(a5)
	move.l #0x00080008,G_DEST_BITS + 10(a5)
	clr.l G_RECT(a5)
	move.l #0x00100010,G_RECT + 4(a5)
	pea G_SOURCE_BITS(a5)
	pea G_DEST_BITS(a5)
	pea G_RECT(a5)
	pea G_RECT(a5)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	move.w #1,G_RECORD + R_STAGE(a5)
	lea G_DEST(a5),a0
	lea G_RECORD + R_PIXELS(a5),a1
	moveq #7,d0
4:	move.l (a0)+,(a1)+
	dbra d0,4b
	bsr write_result
	.word _ExitToShell
write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 5f
	cmp.w #DUP_FN_ERR,d0
	bne 6f
5:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 6f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
6:	rts
clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
7:	clr.l (a0)+
	dbra d0,7b
	rts
set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts
	.even
result_name:	.byte 18
	.ascii "COPYBOUNDS1.result"
