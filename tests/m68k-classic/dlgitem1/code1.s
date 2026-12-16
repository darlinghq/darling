| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dlgitem1 fixture: a dialog with one user item. The program gives the item its drawing procedure with SetDialogItem, gets the item back with
| GetDialogItem (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager: the item of a userItem is the procedure), and gives what it got back to
| the item with SetDialogItem, the way a program does to change an item's box. The dialog is drawn with DrawDialog, which runs the procedure.
| Writes the result record to "DLGITEM1.result" and calls _ExitToShell.
	.include "dlgitem1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_CALLS(a5)
	clr.w G_ITEM(a5)

	lea ditl(pc),a0				| the item list: one user item
	moveq #16,d0
	.word _PtrToHand
	move.l a0,a4

	lea G_RECT(a5),a0			| 40,40 to 140,240
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #140,(a0)+
	move.w #240,(a0)

	clr.l -(sp)				| the DialogPtr
	clr.l -(sp)				| dStorage: NIL
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible: true
	clr.w -(sp)				| procID: documentProc
	move.l #-1,-(sp)			| behind: in front
	clr.w -(sp)				| goAwayFlag: false
	clr.l -(sp)				| refCon
	move.l a4,-(sp)			| the items
	.word _NewDialog
	move.l (sp)+,a3
	move.l a3,G_RECORD + R_DIALOG(a5)
	move.l a3,d0
	beq done

	lea useritem(pc),a0
	move.l a0,G_RECORD + R_PROC(a5)
	lea G_BOX(a5),a0			| the item's box: 10,10 to 30,100
	move.w #10,(a0)+
	move.w #10,(a0)+
	move.w #30,(a0)+
	move.w #100,(a0)
	bsr set_item				| the procedure
	bsr get_item				| and back
	move.l G_ITEMH(a5),G_RECORD + R_GOT(a5)
	move.w G_TYPE(a5),G_RECORD + R_TYPE(a5)
	move.l G_ITEMH(a5),a0
	bsr set_item_a0			| what GetDialogItem gave goes back
	move.l a3,-(sp)
	.word _DrawDialog
	move.w G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.w G_ITEM(a5),G_RECORD + R_ITEM(a5)
	move.l a3,-(sp)
	.word _DisposDialog
done:
	bsr write_result
	.word _ExitToShell

set_item:
	lea useritem(pc),a0
set_item_a0:
	move.l a3,-(sp)
	move.w #1,-(sp)			| item 1
	clr.w -(sp)				| userItem
	move.l a0,-(sp)
	pea G_BOX(a5)
	.word _SetDialogItem
	rts

get_item:
	move.l a3,-(sp)
	move.w #1,-(sp)
	pea G_TYPE(a5)
	pea G_ITEMH(a5)
	pea G_BOX(a5)
	.word _GetDialogItem
	rts

| FUNCTION UserItem (theDialog: DialogPtr; itemNo: INTEGER), the Pascal procedure: the callee pops its parameters.
useritem:
	addq.w #1,G_CALLS(a5)
	move.l (sp)+,a0
	move.w (sp)+,G_ITEM(a5)
	addq.l #4,sp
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
result_name:	.byte 15
	.ascii "DLGITEM1.result"

title:	.byte 1
	.ascii "T"
	.even

ditl:	.word 0
	.long 0
	.word 10, 10, 30, 100
	.byte 0, 0
