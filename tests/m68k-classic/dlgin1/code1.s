| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dialog input fixture dlgin1, an application of Mac OS before Color QuickDraw that has the screen to itself (the classic screen). It makes
| a modal dialog with NewDialog (an OK button, a Cancel button, an edit text and a static text) and runs ModalDialog twice: the first time the user types
| "abc" and clicks OK, the second time the user clicks Cancel. The step, the items ModalDialog gave and the text of the edit item go to the file
| "DGI1.result", which is also written before each dialog, so that the user (drive.py) knows when the dialog is up (Inside Macintosh volume I, Dialog
| Manager: ModalDialog, GetDItem, GetIText).
	.include "dlgin1.inc"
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
	| the list of items in a handle
	move.l #ditl_end - ditl,d0
	.word _NewHandle
	move.l a0,a3
	lea ditl(pc),a0
	move.l (a3),a1
	move.l #ditl_end - ditl,d0
	.word _BlockMove
	clr.l -(sp)
	clr.l -(sp)			| in the application's heap
	pea rect_dlg(pc)
	pea title_dlg(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #1,-(sp)			| dBoxProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)			| no close box
	clr.l -(sp)
	move.l a3,-(sp)
	.word _NewDialog
	move.l (sp)+,a4

	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	clr.l -(sp)
	pea G_RECORD + R_ITEM1(a5)
	.word _ModalDialog
	| the text of the edit item (item 3)
	move.l a4,-(sp)
	move.w #3,-(sp)
	pea G_RECORD + R_TYPE(a5)
	pea G_RECORD + R_H(a5)
	pea G_RECORD + R_RECT(a5)
	.word _GetDItem
	move.l G_RECORD + R_H(a5),-(sp)
	pea G_RECORD + R_TEXT(a5)
	.word _GetIText

	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	clr.l -(sp)
	pea G_RECORD + R_ITEM2(a5)
	.word _ModalDialog

	move.l a4,-(sp)
	.word _DisposDialog
	move.w #3,G_RECORD + R_STEP(a5)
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
	move.l #WRITE_SIZE,G_PB + IO_REQCOUNT(a5)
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
rect_dlg:	.word 80, 60, 200, 300		| top, left, bottom, right (global)
title_dlg:	.byte 0
	.even
| the items: OK (the default item), Cancel, an edit text, a static text
ditl:		.word 3				| the number of items less one
		.long 0
		.word 80, 20, 100, 90
		.byte 4, 2
		.ascii "OK"
		.long 0
		.word 80, 150, 100, 220
		.byte 4, 6
		.ascii "Cancel"
		.long 0
		.word 40, 20, 56, 220
		.byte 144, 0			| an edit text that is disabled: ModalDialog does not return for a click or a key in it
		.even
		.long 0
		.word 12, 20, 28, 220
		.byte 136, 5
		.ascii "Name:"
		.byte 0
ditl_end:
	.even
result_name:	.byte 11
	.ascii "DGI1.result"
