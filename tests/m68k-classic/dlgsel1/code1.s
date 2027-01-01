| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dlgsel1 fixture: a dialog with one edit text item that holds "hello". A character typed into the dialog as it was first shown is
| added before the text, which is not selected; after SelIText over the whole text a typed character replaces it. Observed on Mac OS X 10.14.4
| through the Dialog Manager's Carbon calls. The keys go to DialogSelect as events the program makes itself.
| Writes the result record to "DLGSEL1.result" and calls _ExitToShell.
	.include "dlgsel1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	lea ditl(pc),a0				| the item list: one edit text
	moveq #ditl_end - ditl,d0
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
	move.l a3,d0
	beq done

	move.l a3,-(sp)
	.word _DrawDialog
	bsr type_z
	move.w d0,G_RECORD + R_HIT(a5)
	lea G_RECORD + R_FIRST(a5),a2
	bsr copy_text

	move.l a3,-(sp)				| SelIText (theDialog, itemNo, strtSel, endSel)
	move.w #1,-(sp)
	clr.w -(sp)
	move.w #32767,-(sp)
	.word _SelIText
	bsr type_z
	lea G_RECORD + R_SELECTED(a5),a2
	bsr copy_text

	move.l a3,-(sp)
	.word _DisposDialog
done:
	bsr write_result
	.word _ExitToShell

| a keyDown of z for DialogSelect: d0 = the item hit, 0 when it answered false
type_z:
	lea G_EVENT(a5),a0
	move.w #3,(a0)+				| keyDown
	move.l #0x067A,(a0)+			| key code and character
	clr.l (a0)+
	clr.l (a0)+
	clr.w (a0)
	clr.w G_HIT(a5)
	clr.w -(sp)
	pea G_EVENT(a5)
	pea G_DIALOG(a5)
	pea G_HIT(a5)
	.word _DialogSelect
	moveq #0,d0
	tst.b (sp)+
	beq 1f
	move.w G_HIT(a5),d0
1:	rts

| the length byte and the first 7 characters of the item's text to (a2)
copy_text:
	move.l a3,-(sp)
	move.w #1,-(sp)
	pea G_TYPE(a5)
	pea G_ITEMH(a5)
	pea G_BOX(a5)
	.word _GetDialogItem
	move.l G_ITEMH(a5),-(sp)
	pea G_STRING(a5)
	.word _GetIText
	lea G_STRING(a5),a0
	moveq #7,d0
1:	move.b (a0)+,(a2)+
	dbra d0,1b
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
result_name:	.byte 14
	.ascii "DLGSEL1.result"

title:	.byte 1
	.ascii "T"
	.even

ditl:	.word 0
	.long 0
	.word 10, 10, 30, 100
	.byte 16, 5				| editText
	.ascii "hello"
	.even
ditl_end:
