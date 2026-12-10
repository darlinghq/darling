| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the callback fixture: a pure 68k application whose procedure pointers are called by the Toolbox. It opens a dialog
| (GetNewDialog) and runs ModalDialog with a filter procedure; the filter procedure is called with the dialog, a copy of the event
| record and the item number's address, and sets the item number, which ModalDialog must return. Alert and NoteAlert do the same with
| the filter procedures of their own. It makes a control (GetNewControl), sets and reads its value, finds it with FindControl and calls
| TrackControl with an action procedure, with NIL and with -1 (no mouse button is down, so nothing is tracked). Writes the result
| record to the file "CALLBACK1.result" and calls _ExitToShell.
	.include "callback1.inc"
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
	clr.w G_SEEN(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| dlg = GetNewDialog(128, NIL, (WindowPtr)-1)
	clr.l -(sp)
	move.w #128,-(sp)
	clr.l -(sp)
	move.l #-1,-(sp)
	.word _GetNewDialog
	move.l (sp)+,G_DLG(a5)
	beq done

	| ModalDialog(filter1, @item): the filter procedure sets the item number
	move.w #99,G_ITEM(a5)
	pea filter1(pc)
	pea G_ITEM(a5)
	.word _ModalDialog
	move.w G_ITEM(a5),G_RECORD + R_ITEM(a5)
	move.w G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.w G_SEEN(a5),G_RECORD + R_SEEN(a5)

	| ctl = GetNewControl(128, dlg); SetControlValue(ctl, 5); GetControlValue(ctl)
	clr.l -(sp)
	move.w #128,-(sp)
	move.l G_DLG(a5),-(sp)
	.word _GetNewControl
	move.l (sp)+,G_CTL(a5)
	move.l G_CTL(a5),G_RECORD + R_MORE(a5)
	beq 3f
	move.l G_CTL(a5),-(sp)
	move.w #5,-(sp)
	.word _SetControlValue
	subq.l #2,sp
	move.l G_CTL(a5),-(sp)
	.word _GetControlValue
	move.w (sp)+,G_RECORD + R_CVAL(a5)

	| FindControl((90, 70), dlg, @found) is the control, in its button part
	subq.l #2,sp
	move.l #0x005A0046,-(sp)
	move.l G_DLG(a5),-(sp)
	pea G_FOUND(a5)
	.word _FindControl
	move.w (sp)+,G_RECORD + R_FIND(a5)
	move.l G_FOUND(a5),d0
	cmp.l G_CTL(a5),d0
	bne 2f
	move.w #1,G_RECORD + R_FOUNDEQ(a5)
2:
	| SetControlAction(ctl, action); TrackControl(ctl, pt, action), (ctl, pt, NIL), (ctl, pt, -1): nothing is tracked without a mouse button
	move.l G_CTL(a5),-(sp)
	pea action1(pc)
	.word _SetControlAction
	subq.l #2,sp
	move.l G_CTL(a5),-(sp)
	move.l #0x005A0046,-(sp)
	pea action1(pc)
	.word _TrackControl
	move.w (sp)+,G_RECORD + R_TRACK(a5)
	subq.l #2,sp
	move.l G_CTL(a5),-(sp)
	move.l #0x005A0046,-(sp)
	clr.l -(sp)
	.word _TrackControl
	addq.l #2,sp
	subq.l #2,sp
	move.l G_CTL(a5),-(sp)
	move.l #0x005A0046,-(sp)
	move.l #-1,-(sp)
	.word _TrackControl
	addq.l #2,sp
3:
	move.l G_DLG(a5),-(sp)
	.word _DisposeDialog

	| Alert(129, filter2): the filter procedure sets item 1
	subq.l #2,sp
	move.w #129,-(sp)
	pea filter2(pc)
	.word _Alert
	move.w (sp)+,G_RECORD + R_ALERT(a5)
	| NoteAlert(129, filter3): the filter procedure sets item 2
	subq.l #2,sp
	move.w #129,-(sp)
	pea filter3(pc)
	.word _NoteAlert
	move.w (sp)+,G_RECORD + R_NOTE(a5)
done:
	bsr write_result
	.word _ExitToShell

| FUNCTION filter1(dialog: DialogPtr; VAR event: EventRecord; VAR itemHit: INTEGER): BOOLEAN. On entry: the return address, then the item
| number's address, the event's address, the dialog and the result space. Returns TRUE, with itemHit 2, once it has seen a null event
| and has been called three times.
filter1:
	move.l 4(sp),a0			| @itemHit
	move.l 8(sp),a1			| @event
	move.l 12(sp),d0		| the dialog
	cmp.l G_DLG(a5),d0
	bne 1f
	move.w #1,G_RECORD + R_DLGEQ(a5)
1:	addq.w #1,G_CALLS(a5)
	moveq #0,d1
	move.w (a1),d1			| event.what
	cmp.w #15,d1
	bhi 2f
	moveq #1,d2
	lsl.w d1,d2
	or.w d2,G_SEEN(a5)		| bit n for an event of kind n
2:	tst.l 6(a1)			| event.when
	beq 3f
	move.w #1,G_RECORD + R_WHEN(a5)
3:	clr.b 16(sp)			| FALSE
	cmp.w #3,G_CALLS(a5)
	blo 4f
	move.w G_SEEN(a5),d2
	btst #0,d2			| a null event
	beq 4f
	move.w #2,(a0)
	move.b #1,16(sp)		| TRUE, in the high byte of the result word
4:	move.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

| the Alert filter procedures: TRUE on the first call, with the item number they set
filter2:
	move.l 4(sp),a0
	move.w #1,(a0)
	bra.s filter_true
filter3:
	move.l 4(sp),a0
	move.w #2,(a0)
filter_true:
	move.b #1,16(sp)
	move.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

| PROCEDURE action1(control: ControlHandle; part: INTEGER): not reached without a mouse button
action1:
	move.l (sp)+,a0
	addq.l #6,sp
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
result_name:	.byte 16
	.ascii "CALLBACK1.result"
