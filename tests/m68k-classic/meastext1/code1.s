| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the MeasureText fixture meastext1: MeasureText fills charLocs with the width of the text up to each byte, count + 1 integers that begin
| with 0 (Inside Macintosh: Text, "MeasureText"). The same widths are asked of TextWidth. They go to the file "MEASTEXT1.result".
	.include "meastext1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro WIDTH n
	clr.w -(sp)
	pea text(pc)
	clr.w -(sp)
	move.w #\n,-(sp)
	.word _TextWidth
	move.w (sp)+,G_RECORD + R_WIDTHS + 2 * (\n - 1)(a5)
	.endm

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
	pea G_PORT(a5)
	.word _OpenPort

	move.w #1,G_RECORD + R_STAGE(a5)
	move.w #GUARD,G_RECORD + R_GUARD(a5)
	move.w #4,-(sp)
	pea text(pc)
	pea G_RECORD + R_LOCS(a5)
	.word _MeasureText
	move.w #2,G_RECORD + R_STAGE(a5)
	WIDTH 1
	WIDTH 2
	WIDTH 3
	WIDTH 4
	move.w #3,G_RECORD + R_STAGE(a5)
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
text:		.ascii "Wilt"
	.even
result_name:	.byte 16
	.ascii "MEASTEXT1.result"
