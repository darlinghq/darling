| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the modal filter fixture: a pure 68k application with a dialog record in storage of its own, whose modal filter
| procedure looks at the update event of the dialog; what it saw goes to "DFL1.result" in its folder.
	.include "dlgfilter1.inc"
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

	move.l #170,d0			| a dialog record in storage of the program
	.word _NewPtrClear
	move.l a0,G_STORAGE(a5)
	clr.l -(sp)			| the dialog
	move.w #128,-(sp)
	move.l G_STORAGE(a5),-(sp)
	move.l #-1,-(sp)		| in front
	.word _GetNewDialog
	move.l (sp)+,G_DIALOG(a5)
	move.l G_DIALOG(a5),d0
	cmp.l G_STORAGE(a5),d0
	seq G_RECORD + R_STORAGE(a5)

	move.l G_DIALOG(a5),-(sp)
	.word _ShowWindow

	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,G_START(a5)
	clr.w G_ITEM(a5)
	pea filter(pc)
	pea G_ITEM(a5)
	.word _ModalDialog
	move.w G_ITEM(a5),G_RECORD + R_ITEM(a5)

	bsr write_result
	.word _ExitToShell

| FUNCTION Filter(theDialog: DialogPtr; VAR theEvent: EventRecord; VAR itemHit: Integer): Boolean
| For the update event of the dialog: whether its message and theDialog are the dialog that GetNewDialog returned; item 1 ends the dialog.
| With no update event in ten seconds item 2 ends it.
filter:
	move.l 8(sp),a0
	cmp.w #UPDATE_EVT,(a0)
	bne 2f
	st G_RECORD + R_UPDATE(a5)
	move.l 2(a0),d0
	cmp.l G_DIALOG(a5),d0
	seq G_RECORD + R_MESSAGE(a5)
	move.l 12(sp),d0
	cmp.l G_DIALOG(a5),d0
	seq G_RECORD + R_DIALOG(a5)
	moveq #1,d0
	bra 3f
2:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	sub.l G_START(a5),d0
	cmp.l #600,d0
	blt 4f
	moveq #2,d0
3:	move.l 4(sp),a0
	move.w d0,(a0)
	move.b #1,16(sp)
	bra 5f
4:	clr.b 16(sp)
5:	move.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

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
	.ascii "DFL1.result"
