| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the openrf1 fixture: main. Opens resource files by name relative to the default directory with OpenRFPerm and OpenResFile. Writes the 32-byte result record to the file "OPENRF1.result" in the default
| directory, then _ExitToShell.
	.include "openrf1.inc"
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
	.word _CurResFile
	move.w (sp)+,G_RECORD + R_APP(a5)
	clr.w -(sp)
	pea data_name(pc)
	clr.w -(sp)			| vRefNum 0: the default volume and directory
	move.w #1,-(sp)			| fsRdPerm
	.word _OpenRFPerm
	move.w (sp)+,G_RECORD + R_REF(a5)
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR(a5)
	bsr count_strs
	move.w d0,G_RECORD + R_CNT1(a5)
	move.w G_RECORD + R_APP(a5),-(sp)
	.word _UseResFile		| the application is the current file again: opening the open fork must not change that
	clr.w -(sp)
	pea missing_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REF2(a5)
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR2(a5)
	clr.w -(sp)
	pea data_name(pc)
	.word _OpenResFile
	move.w (sp)+,G_RECORD + R_REF3(a5)
	clr.w -(sp)
	.word _CurResFile
	move.w (sp)+,G_RECORD + R_CUR(a5)
	bsr count_strs
	move.w d0,G_RECORD + R_CNT2(a5)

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

count_strs:
	clr.w -(sp)
	move.l #0x53545220,-(sp)	| STR 
	.word _CountResources
	move.w (sp)+,d0
	rts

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
data_name:	.byte 5
	.ascii "data1"
missing_name:	.byte 10
	.ascii "no such fi"
	.even
result_name:	.byte 14
	.ascii "OPENRF1.result"
