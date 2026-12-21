| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the point fixture pt1, a 24-bit application. It calls SetPt (a point built from h and v), AddPt, SubPt and EqualPt and writes the
| results to the file "PT1.result".
	.include "pt1.inc"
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

	move.w #1,G_RECORD + R_STAGE(a5)
	| SetPt(VAR pt, h, v)
	clr.l G_RECORD + R_SET(a5)
	pea G_RECORD + R_SET(a5)
	move.w #40,-(sp)
	move.w #-7,-(sp)
	.word _SetPt

	move.w #2,G_RECORD + R_STAGE(a5)
	| AddPt(src, VAR dst) and SubPt: src (h 1, v 2) is passed by value (v in the high word), dst is (h 10, v 20)
	move.w #20,G_RECORD + R_ADD(a5)
	move.w #10,G_RECORD + R_ADD + 2(a5)
	move.w #20,G_RECORD + R_SUB(a5)
	move.w #10,G_RECORD + R_SUB + 2(a5)
	move.l #0x00020001,-(sp)
	pea G_RECORD + R_ADD(a5)
	.word _AddPt
	move.l #0x00020001,-(sp)
	pea G_RECORD + R_SUB(a5)
	.word _SubPt

	move.w #3,G_RECORD + R_STAGE(a5)
	| EqualPt(a, b): a function result, then the two points
	clr.w -(sp)
	move.l #0x00020001,-(sp)
	move.l #0x00020001,-(sp)
	.word _EqualPt
	move.w (sp)+,d0
	lsr.w #8,d0
	move.b d0,G_RECORD + R_EQ(a5)
	clr.w -(sp)
	move.l #0x00020001,-(sp)
	move.l #0x00030001,-(sp)
	.word _EqualPt
	move.w (sp)+,d0
	lsr.w #8,d0
	move.b d0,G_RECORD + R_EQ + 1(a5)

	move.w #4,G_RECORD + R_STAGE(a5)
	| PtToAngle uses the proportions of the rectangle: cardinal points and its top-right corner.
	lea angle_points(pc),a0
	lea G_RECORD + R_ANGLES(a5),a1
	moveq #4,d0
10:	pea angle_rect(pc)
	move.l (a0)+,-(sp)
	move.l a1,-(sp)
	.word _PtToAngle
	addq.l #2,a1
	dbra d0,10b

	move.w #5,G_RECORD + R_STAGE(a5)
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
result_name:	.byte 10
	.ascii "PT1.result"
	.even
angle_rect:	.word 0, 0, 40, 100
angle_points:	.long 0x00000032, 0x00140064, 0x00280032, 0x00140000, 0x00000064
