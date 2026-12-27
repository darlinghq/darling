| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the gmenu1 fixture: main. Reads a MENU resource with GetMenu after a GetNamedResource that failed, and a menu that is not there, and records ResError after each. Writes the 32-byte result record to the file "GMENU1.result" in the default
| directory, then _ExitToShell.
	.include "gmenu1.inc"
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
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	bsr set_error
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR_NAMED(a5)
	clr.l -(sp)
	move.l #0x4E4F5045,-(sp)	| 'NOPE'
	move.w #1,-(sp)
	.word _GetResource
	addq.l #4,sp
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR_MISSING(a5)
	bsr set_error
	clr.l -(sp)
	move.l #0x4D454E55,-(sp)	| 'MENU'
	move.w #1000,-(sp)
	.word _GetResource
	addq.l #4,sp
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR_RES(a5)
	bsr set_error			| the error is back for the next call
	clr.l -(sp)
	move.w #1000,-(sp)
	.word _GetMenu
	move.l (sp)+,G_RECORD + R_MENU(a5)
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR_AFTER(a5)
	bsr set_error
	clr.l -(sp)
	move.w #1234,-(sp)
	.word _GetMenu
	move.l (sp)+,G_RECORD + R_NOMENU(a5)
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_ERR_NOMENU(a5)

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

| leaves resNotFound in ResError
set_error:
	clr.l -(sp)
	move.l #0x4E4F5045,-(sp)	| 'NOPE'
	pea result_name(pc)
	.word _GetNamedResource
	addq.l #4,sp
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

result_name:	.byte 14
	.ascii "GMENU1.result"
