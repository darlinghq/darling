| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dialog storage fixture dlgstore1 (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager, "The Dialog Record",
| GetNewDialog, SetDialogItem and CloseDialog). Steps:
|   1. GetNewDialog(128, storage, -1): the dialog is the storage, which holds the DialogRecord.
|   2. The application writes refCon in the storage: GetWRefCon gives it.
|   3. The procedure of a user item gets the storage as its dialog, from DrawDialog.
|   4. CloseDialog leaves the storage as it is, and no window is in front.
| The record goes to DSTO.r1.
	.include "dlgstore1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_STORAGE(a5),a0
	move.w #(-G_STORAGE - 8) / 4,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_R + R_STAGE(a5)
	lea G_STORAGE(a5),a2
	move.l a2,G_R + R_STORAGE(a5)
	clr.l -(sp)
	move.w #128,-(sp)
	move.l a2,-(sp)
	move.l #-1,-(sp)
	.word _GetNewDialog
	move.l (sp)+,d0
	move.l d0,G_R + R_DIALOG(a5)
	beq done
	move.w WINDOW_KIND(a2),G_R + R_KIND(a5)
	move.l REF_CON(a2),G_R + R_REFCON(a5)
	move.l TEXT_H(a2),G_R + R_TEXTH(a5)
	move.w DEF_ITEM(a2),G_R + R_DEFITEM(a5)
	clr.l -(sp)
	.word _FrontWindow
	move.l (sp)+,G_R + R_FRONT(a5)
	move.l WINDOW_LIST,G_R + R_LIST(a5)

	move.w #2,G_R + R_STAGE(a5)
	move.l #REFCON,REF_CON(a2)
	clr.l -(sp)
	move.l a2,-(sp)
	.word _GetWRefCon
	move.l (sp)+,G_R + R_WRITTEN(a5)

	move.w #3,G_R + R_STAGE(a5)
	clr.l G_RECT(a5)
	move.l #0x000A000A,G_RECT + 4(a5)
	move.l a2,-(sp)
	move.w #2,-(sp)
	clr.w -(sp)			| userItem, enabled
	pea user_item(pc)
	pea G_RECT(a5)
	.word _SetDItem
	move.l a2,-(sp)
	.word _DrawDialog

	move.w #4,G_R + R_STAGE(a5)
	move.l a2,-(sp)
	.word _CloseDialog
	move.l REF_CON(a2),G_R + R_AFTER(a5)
	clr.l -(sp)
	.word _FrontWindow
	move.l (sp)+,G_R + R_CLOSED(a5)
	move.w #5,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

| PROCEDURE UserItem(theDialog: DialogPtr; itemNo: INTEGER)
user_item:
	move.l 6(sp),G_R + R_ITEM(a5)
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| Writes the record to DSTO.r1
write_file:
	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_R(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #R_SIZE,G_PB + IO_REQCOUNT(a5)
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

	.even
name_r1:	.byte 7
	.ascii "DSTO.r1"
