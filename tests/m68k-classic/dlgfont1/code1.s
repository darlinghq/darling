| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dialog font fixture dlgfont1: a program sets the font of the dialogs it makes afterwards by storing the font number into the
| low-memory global DlgFont, and the graphics port of such a dialog has that font (Inside Macintosh volume I, Dialog Manager, SetDAFont). The
| fonts of the ports go to the file "DLGFONT1.result".
	.include "dlgfont1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	bsr dialog_font
	move.w d0,G_RECORD + R_FONT0(a5)
	move.w #4,DlgFont
	bsr dialog_font
	move.w d0,G_RECORD + R_FONT4(a5)
	move.w #3,DlgFont
	bsr dialog_font
	move.w d0,G_RECORD + R_FONT3(a5)
	clr.w DlgFont
	bsr dialog_font
	move.w d0,G_RECORD + R_FONT0A(a5)
	bsr write_result
	.word _ExitToShell

| Makes an invisible dialog without items; its port's font is in d0
dialog_font:
	moveq #2,d0
	.word _NewHandle
	move.l (a0),a1
	move.w #-1,(a1)			| the number of items less one
	clr.l -(sp)
	clr.l -(sp)			| in the application's heap
	pea rect_dlg(pc)
	pea title_dlg(pc)
	clr.w -(sp)			| invisible
	move.w #1,-(sp)			| dBoxProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)			| no close box
	clr.l -(sp)
	move.l a0,-(sp)
	.word _NewDialog
	move.l (sp)+,a0
	move.w GP_TXFONT(a0),d0
	rts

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
rect_dlg:	.word 80, 60, 200, 300		| top, left, bottom, right (global)
title_dlg:	.byte 0
	.even
result_name:	.byte 15
	.ascii "DLGFONT1.result"
