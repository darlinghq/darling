| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Window Manager ShowHide fixture showhide1, a 24-bit application. It makes an invisible window, shows and hides it with ShowHide and reads the visible byte
| of the window record after each call, and writes them to the file "SHOWHIDE1.result".
	.include "showhide1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro VIS field
	move.l G_WIN(a5),a0
	move.b 110(a0),G_RECORD + \field(a5)
	.endm

	.macro SHOWHIDE flag
	move.l G_WIN(a5),-(sp)
	move.w #\flag,-(sp)
	.word _ShowHide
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

	move.w #1,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	clr.l -(sp)			| in the application's heap
	pea rect_w(pc)
	pea title_w(pc)
	clr.w -(sp)			| invisible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	VIS R_VIS

	move.w #2,G_RECORD + R_STAGE(a5)
	SHOWHIDE 0x0100			| ShowHide(window, TRUE)
	VIS R_VIS + 1
	SHOWHIDE 0x0100			| showing a shown window changes nothing
	VIS R_VIS + 2

	move.w #3,G_RECORD + R_STAGE(a5)
	SHOWHIDE 0x0000			| ShowHide(window, FALSE)
	VIS R_VIS + 3
	SHOWHIDE 0x0000
	VIS R_VIS + 4

	move.w #4,G_RECORD + R_STAGE(a5)
	SHOWHIDE 0x0100
	VIS R_VIS + 5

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
rect_w:		.word 50, 50, 150, 250		| top, left, bottom, right (global)
title_w:	.byte 4
	.ascii "pixl"
	.even
result_name:	.byte 16
	.ascii "SHOWHIDE1.result"
