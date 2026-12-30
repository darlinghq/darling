| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the control storage fixture ctlstore1 (Inside Macintosh: Macintosh Toolbox Essentials, "The Control Record", "The Dialog Record" and
| "Writing an Event Filter Function for Alert and Modal Dialog Boxes"; Text, "The Edit Record"). Steps:
|   1. NewWindow in storage of the application, and two controls: contrlOwner, nextControl and the window's controlList.
|   2. The application writes contrlVis and contrlRect: FindControl and ShowControl use them.
|   3. TENew: inPort is the window.
|   4. GetNewDialog in storage of the application: its edit record, its item list and its control.
|   5. ModalDialog with a filter function, while the window behind has something to update: the filter gets the update events of both.
|   6. GetNextEvent: the window behind still has its update event.
|   7. A window in a block from NewPtr: CloseWindow leaves the block, DisposWindow releases it.
| The record goes to CSTO.r1.
	.include "ctlstore1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_DIALOG(a5),a0
	move.w #(-G_DIALOG - 8) / 2,d0
1:	clr.w (a0)+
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
	lea G_WINDOW(a5),a2
	move.l a2,G_R + R_WINDOW(a5)
	move.l a2,a0
	bsr new_window
	move.w #10,d3
	bsr new_control
	move.l d0,G_CTL1(a5)
	move.w #40,d3
	bsr new_control
	move.l d0,G_CTL2(a5)
	move.l G_CTL1(a5),a0
	move.l (a0),a0
	move.l CTL_OWNER(a0),G_R + R_OWNER1(a5)
	move.l CTL_NEXT(a0),d1
	move.l G_CTL2(a5),a0
	move.l (a0),a0
	move.l CTL_OWNER(a0),G_R + R_OWNER2(a5)
	tst.l d1
	bne 2f
	move.l CTL_NEXT(a0),d1
	cmp.l G_CTL1(a5),d1
	bne 2f
	move.l CONTROL_LIST(a2),d1
	cmp.l G_CTL2(a5),d1
	bne 2f
	move.w #1,G_R + R_CTL1_FOUND(a5)
2:
	move.w #2,G_R + R_STAGE(a5)
	move.l G_CTL1(a5),a0
	move.l (a0),a0
	clr.b CTL_VIS(a0)
	move.l #0x0046000C,CTL_RECT(a0)		| 70, 12, 90, 90
	move.l #0x005A005A,CTL_RECT + 4(a0)
	bsr find_control
	move.w d0,G_R + R_HIDDEN(a5)
	move.l G_CTL1(a5),-(sp)
	.word _ShowControl
	bsr find_control
	move.w d0,G_R + R_PART(a5)

	move.w #3,G_R + R_STAGE(a5)
	move.l a2,-(sp)
	.word _SetPort
	clr.l -(sp)
	pea text_rect(pc)
	pea text_rect(pc)
	.word _TENew
	move.l (sp)+,a0
	move.l (a0),a0
	move.l IN_PORT(a0),G_R + R_INPORT(a5)

	move.w #4,G_R + R_STAGE(a5)
	lea G_DIALOG(a5),a3
	move.l a3,G_R + R_DIALOG(a5)
	clr.l -(sp)
	move.w #128,-(sp)
	move.l a3,-(sp)
	move.l #-1,-(sp)
	.word _GetNewDialog
	move.l (sp)+,d0
	cmp.l a3,d0
	bne done
	move.l TEXT_H(a3),a0
	move.l (a0),a0
	move.l IN_PORT(a0),G_R + R_DLGPORT(a5)
	move.l CONTROL_LIST(a3),G_R + R_DLGLIST(a5)
	move.l ITEMS(a3),d0
	beq done
	move.l d0,a0
	move.l (a0),a0
	move.l 2(a0),G_R + R_ITEMH(a5)
	move.l a3,-(sp)
	move.w #1,-(sp)
	pea G_KIND(a5)
	pea G_R + R_CTLH(a5)
	pea G_RECT(a5)
	.word _GetDItem
	move.l G_R + R_CTLH(a5),a0
	move.l (a0),a0
	move.l CTL_OWNER(a0),G_R + R_DLGOWNER(a5)

	move.w #5,G_R + R_STAGE(a5)
	move.l a2,-(sp)
	.word _SetPort
	pea text_rect(pc)
	.word _InvalRect
	pea filter(pc)
	pea G_R + R_HIT(a5)
	.word _ModalDialog

	move.w #6,G_R + R_STAGE(a5)
	clr.w -(sp)
	move.w #64,-(sp)			| updateMask
	pea G_EVENT(a5)
	.word _GetNextEvent
	tst.w (sp)+
	beq 3f
	move.w G_EVENT(a5),G_R + R_EVENT(a5)
	move.l G_EVENT + 2(a5),G_R + R_MESSAGE(a5)
3:	move.l a2,-(sp)
	.word _BeginUpdate
	move.l a2,-(sp)
	.word _EndUpdate
	move.l a3,-(sp)
	.word _DisposDialog

	move.w #7,G_R + R_STAGE(a5)
	move.l #156,d0
	.word _NewPtr
	move.l a0,a4
	bsr new_window
	move.l a4,-(sp)
	.word _CloseWindow
	move.l a4,a0
	.word _GetPtrSize
	move.l d0,G_R + R_CLOSED(a5)
	move.l a4,a0
	bsr new_window
	move.l a4,-(sp)
	.word _DisposWindow
	move.l a4,a0
	.word _GetPtrSize
	move.l d0,G_R + R_DISPOSED(a5)
	move.w #8,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

| A window in the storage at a0
new_window:
	clr.l -(sp)
	move.l a0,-(sp)
	pea window_rect(pc)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	addq.l #4,sp
	rts

| A check box at the top d3 of the window a2; the ControlHandle in d0
new_control:
	move.w d3,G_RECT(a5)
	move.w #12,G_RECT + 2(a5)
	add.w #20,d3
	move.w d3,G_RECT + 4(a5)
	move.w #90,G_RECT + 6(a5)
	clr.l -(sp)
	move.l a2,-(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)
	clr.w -(sp)
	clr.w -(sp)
	move.w #1,-(sp)
	move.w #1,-(sp)
	clr.l -(sp)
	.word _NewControl
	move.l (sp)+,d0
	rts

| FindControl at (80, 20): the part in d0, 0 when the control there is not the first one
find_control:
	clr.w -(sp)
	move.l #0x00500014,-(sp)
	move.l a2,-(sp)
	pea G_EVENT(a5)
	.word _FindControl
	move.w (sp)+,d0
	beq 1f
	move.l G_EVENT(a5),d1
	cmp.l G_CTL1(a5),d1
	beq 1f
	moveq #0,d0
1:	rts

| FUNCTION Filter(theDialog: DialogPtr; VAR theEvent: EventRecord; VAR itemHit: INTEGER): BOOLEAN. Ends the dialog with item 9 at the first null
| event after two update events, or at the 200th call.
filter:
	move.l 8(sp),a0				| theEvent
	move.w (a0),d0
	cmp.w #UPDATE_EVT,d0
	bne 1f
	move.w G_R + R_UPDATES(a5),d1
	cmp.w #4,d1
	bge 1f
	addq.w #1,G_R + R_UPDATES(a5)
	lsl.w #2,d1
	lea G_R + R_UPDATED(a5),a1
	move.l 2(a0),0(a1,d1.w)
1:	clr.w 16(sp)
	addq.w #1,G_CALLS(a5)
	cmp.w #200,G_CALLS(a5)
	bge 2f
	tst.w d0
	bne 3f
	cmp.w #2,G_R + R_UPDATES(a5)
	blt 3f
2:	move.l 4(sp),a0				| itemHit
	move.w #9,(a0)
	move.w #0x0100,16(sp)
3:	move.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

| Writes the record to CSTO.r1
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
	.ascii "CSTO.r1"
window_rect:	.word 60, 60, 200, 260		| top, left, bottom, right
text_rect:	.word 100, 10, 130, 150
title:	.byte 4
	.ascii "Test"
	.even
