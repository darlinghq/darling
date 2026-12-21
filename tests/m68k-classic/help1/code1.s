| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the help1 fixture: main. Switches balloon help on and asks the Help Manager about it. Writes the 32-byte result record to the file "HELP1.result" in the default
| directory, then _ExitToShell.
	.include "help1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w -(sp)
	move.w #0x0003,d0			| HMGetBalloons (Pack14 selector 3)
	.word _Pack14
	move.w (sp)+,G_RECORD + R_ON0(a5)
	clr.w -(sp)
	move.w #0x0100,-(sp)		| TRUE
	move.w #0x0104,d0			| HMSetBalloons
	.word _Pack14
	move.w (sp)+,G_RECORD + R_SET(a5)
	clr.w -(sp)
	move.w #0x0003,d0
	.word _Pack14
	move.w (sp)+,G_RECORD + R_ON1(a5)
	clr.w -(sp)
	move.w #0x0007,d0			| HMIsBalloon
	.word _Pack14
	move.w (sp)+,G_RECORD + R_IS(a5)
	clr.w -(sp)
	move.w #0x0002,d0			| HMRemoveBalloon
	.word _Pack14
	move.w (sp)+,G_RECORD + R_REMOVE(a5)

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

result_name:	.byte 12
	.ascii "HELP1.result"
