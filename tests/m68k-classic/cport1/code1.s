| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the cport1 fixture: main. Asks for the two Window Manager ports. Writes the 32-byte result record to the file "CPORT1.result" in the default
| directory, then _ExitToShell.
	.include "cport1.inc"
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
	.word _InitCursor
	clr.l G_P1(a5)
	clr.l G_P2(a5)
	pea G_P1(a5)
	.word _GetWMgrPort
	pea G_P2(a5)
	.word _GetCWMgrPort
	move.l G_P1(a5),G_RECORD + R_WPORT(a5)
	move.l G_P2(a5),d0
	move.l d0,G_RECORD + R_CPORT(a5)
	beq 9f
	move.l d0,a0
	move.w GP_PORTRECT + 6(a0),d1
	sub.w GP_PORTRECT + 2(a0),d1
	move.w d1,G_RECORD + R_WIDTH(a5)
	move.w GP_PORTRECT + 4(a0),d1
	sub.w GP_PORTRECT(a0),d1
	move.w d1,G_RECORD + R_HEIGHT(a5)
9:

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
	.ascii "CPORT1.result"
