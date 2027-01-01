| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the control variant fixture: a pure 68k application that makes a push button, a check box and a radio button with NewControl
| and asks GetControlVariant for each, and for the check box of a dialog's item list; what it saw goes to "CTV1.result" in its folder.
	.include "ctlvar1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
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

	clr.l -(sp)			| the dialog
	move.w #128,-(sp)
	clr.l -(sp)			| no storage of its own
	move.l #-1,-(sp)		| in front
	.word _GetNewDialog
	move.l (sp)+,G_DIALOG(a5)

	moveq #0,d3
	lea G_RECORD + R_PUSH(a5),a2
	bsr variant_of_new
	moveq #1,d3
	lea G_RECORD + R_CHECK(a5),a2
	bsr variant_of_new
	moveq #2,d3
	lea G_RECORD + R_RADIO(a5),a2
	bsr variant_of_new

	move.l G_DIALOG(a5),-(sp)
	move.w #1,-(sp)
	pea G_TYPE(a5)
	pea G_ITEM(a5)
	pea G_BOX(a5)
	.word _GetDialogItem
	clr.w -(sp)
	move.l G_ITEM(a5),-(sp)
	.word _GetControlVariant
	move.w (sp)+,G_RECORD + R_ITEM(a5)

	bsr write_result
	.word _ExitToShell

| Makes a control of the procID d3 in the dialog's window and stores its variation code at (a2)
variant_of_new:
	clr.l -(sp)			| the control
	move.l G_DIALOG(a5),-(sp)
	pea bounds(pc)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| value
	clr.w -(sp)			| minimum
	move.w #1,-(sp)			| maximum
	move.w d3,-(sp)			| procID
	clr.l -(sp)			| refCon
	.word _NewControl
	move.l (sp)+,d4
	clr.w -(sp)
	move.l d4,-(sp)
	.word _GetControlVariant
	move.w (sp)+,(a2)
	rts

	.even
bounds:	.word 60, 20, 80, 160
title:	.byte 3
	.ascii "Box"
	.even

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
result_name:	.byte 11
	.ascii "CTV1.result"
