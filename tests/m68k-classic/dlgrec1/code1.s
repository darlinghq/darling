| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dlgrec1 fixture: a program makes a dialog record itself (Inside Macintosh volume I, Dialog Manager, "The DialogRecord
| Data Type"): a window in a pointer block of its own of 170 bytes, an item list with a static text, an edit text and a user item,
| each item with its handle, and the fields after the WindowRecord. UpdateDialog draws it and calls the user item's procedure,
| GetDialogItem gives its handles. A record that does not hold exactly an item list, and a block that holds a WindowRecord only, are
| not taken for a dialog. Writes the result record to the file "DLGREC1.result" and calls _ExitToShell.
	.include "dlgrec1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	pea G_QD + 202(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.l #170,d0
	.word _NewPtrClear
	move.l a0,a2				| the storage
	lea G_RECT(a5),a0			| 40,40 to 200,300
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #200,(a0)+
	move.w #300,(a0)
	clr.l -(sp)				| the WindowPtr
	move.l a2,-(sp)				| wStorage
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	move.w #2,-(sp)				| plainDBox
	move.l #-1,-(sp)			| behind: in front
	clr.w -(sp)				| goAwayFlag
	clr.l -(sp)				| refCon
	.word _NewWindow
	move.l (sp)+,a3
	cmp.l a2,a3
	seq d0
	and.l #1,d0
	move.l d0,G_RECORD + R_OWN(a5)
	move.l a3,-(sp)
	.word _SetPort
	move.w #135,108(a2)			| windowKind: the program's own

	lea label+1(pc),a0
	moveq #5,d0
	.word _PtrToHand
	move.l a0,G_LABEL(a5)
	.word _HLock				| the static text's handle carries a flag byte in 24-bit mode
	lea label+1(pc),a0
	moveq #5,d0
	.word _PtrToHand
	move.l a0,G_EDIT(a5)

	clr.w G_CLOSE(a5)

	clr.l -(sp)				| the button: a control of the window, not a handle of the zone
	move.l a3,-(sp)
	lea G_RECT(a5),a0
	move.w #80,(a0)+
	move.w #130,(a0)+
	move.w #100,(a0)+
	move.w #220,(a0)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	clr.w -(sp)				| value
	clr.w -(sp)				| min
	move.w #1,-(sp)				| max
	clr.w -(sp)				| pushButProc
	clr.l -(sp)				| refCon
	.word _NewControl
	move.l (sp)+,G_CONTROL(a5)

	clr.l -(sp)				| the items handle: the 'DITL' resource, locked, with its bits set
	move.l #0x4449544C,-(sp)
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a4
	move.l a4,a0
	.word _HLock
	move.l a4,a0
	.word _HNoPurge
	move.l a4,a0
	.word _HSetRBit
	move.l (a4),a0
	move.l G_LABEL(a5),2(a0)
	move.l G_EDIT(a5),2+14(a0)
	lea user_item(pc),a1
	move.l a1,2+28(a0)
	move.l G_CONTROL(a5),2+42(a0)
	move.l G_LABEL(a5),2+56(a0)

	move.l a4,156(a2)			| items
	clr.l 160(a2)				| textH
	move.w #-1,164(a2)			| editField
	move.w #-1,166(a2)			| editOpen
	move.w #1,168(a2)			| aDefItem

	move.l a3,-(sp)
	move.l 24(a2),-(sp)			| the port's visRgn
	.word _UpdtDialog
	move.l G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.w #10,d5				| the static text's rectangle
	bsr any_black
	move.l d0,G_RECORD + R_LABEL(a5)
	move.w #40,d5				| the edit text's rectangle
	bsr any_black
	move.l d0,G_RECORD + R_EDIT(a5)

	move.w #125,d5				| the static text behind the user item, drawn after its procedure's calls
	bsr any_black
	move.l d0,G_RECORD + R_AFTER(a5)
	move.w #4,d5
	bsr get_item
	move.l G_HANDLE(a5),d0
	cmp.l G_CONTROL(a5),d0
	seq d0
	and.l #1,d0
	move.l d0,G_RECORD + R_CTRL(a5)
	clr.w -(sp)				| FindDialogItem in the button
	move.l a3,-(sp)
	move.l #0x005A00AF,-(sp)		| 90,175
	.word _FindDItem
	moveq #0,d0
	move.w (sp)+,d0
	move.l d0,G_RECORD + R_FOUND(a5)

	move.w #1,d5
	bsr get_item
	move.l G_HANDLE(a5),d0
	cmp.l G_LABEL(a5),d0
	seq d0
	and.l #1,d0
	move.l d0,G_RECORD + R_GOT1(a5)
	move.w #3,d5
	bsr get_item
	lea user_item(pc),a0
	cmp.l G_HANDLE(a5),a0
	seq d0
	and.l #1,d0
	move.l d0,G_RECORD + R_GOT3(a5)

| typing and clicking: DialogSelect with events the program makes itself

	lea G_RECT(a5),a0			| the record over the edit text item
	move.w #40,(a0)+
	move.w #10,(a0)+
	move.w #60,(a0)+
	move.w #120,(a0)
	clr.l -(sp)
	pea G_RECT(a5)
	pea G_RECT(a5)
	.word _TENew
	move.l (sp)+,160(a2)
	pea label+1(pc)
	move.l #5,-(sp)
	move.l 160(a2),-(sp)
	.word _TESetText
	move.l #5,-(sp)
	move.l #5,-(sp)
	move.l 160(a2),-(sp)
	.word _TESetSelect
	move.w #1,164(a2)			| editField: the second item

| a window whose kind is negative is a desk accessory's and keeps its events; one with a kind of the program's own is not a
| dialog event (IsDialogEvent), but DialogSelect, called on it, works on the record
	move.w #-5,108(a2)
	bsr key_event
	bsr select
	move.l d0,G_RECORD + R_OTHERKIND(a5)
	move.w #135,108(a2)
	bsr key_event
	clr.w -(sp)
	pea G_EVENT(a5)
	.word _IsDialogEvent
	moveq #0,d0
	move.b (sp)+,d0
	move.l d0,G_RECORD + R_ISDIALOG(a5)
	bsr select
	move.l d0,G_RECORD + R_OWNKIND(a5)
	move.w #2,108(a2)			| dialogKind

	bsr key_event
	bsr select
	move.l d0,G_RECORD + R_TYPED(a5)
	move.l G_EDIT(a5),a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_LENGTH(a5)
	moveq #0,d0
	move.w 164(a2),d0
	move.l d0,G_RECORD + R_FIELD(a5)

	lea G_EVENT(a5),a0			| a click in the middle of the user item: 95,35 in the window
	move.w #1,(a0)+				| mouseDown
	move.l a3,(a0)+
	clr.l (a0)+
	move.w #135,(a0)+			| where, in global coordinates: the content starts at 40,40
	move.w #75,(a0)+
	clr.w (a0)
	bsr select
	move.l d0,G_RECORD + R_CLICKED(a5)

| SelectDialogItemText gives the edit text item the record and selects its text, so that a key replaces it
	move.w #-1,164(a2)
	move.l a3,-(sp)
	move.w #2,-(sp)
	clr.w -(sp)
	move.w #32767,-(sp)
	.word _SelIText
	moveq #0,d0
	move.w 164(a2),d0
	move.l d0,G_RECORD + R_SELFIELD(a5)
	bsr key_event
	bsr select
	move.l G_EDIT(a5),a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SELLENGTH(a5)

| HideDialogItem, ShowDialogItem and SetDialogItem keep what they change in the program's item list
	move.l a3,-(sp)
	move.w #1,-(sp)
	.word _HideDItem
	move.l (a4),a0
	moveq #0,d0
	move.w 2+6(a0),d0
	move.l d0,G_RECORD + R_HIDDEN(a5)
	move.l a3,-(sp)
	move.w #1,-(sp)
	.word _ShowDItem
	move.l (a4),a0
	moveq #0,d0
	move.w 2+6(a0),d0
	move.l d0,G_RECORD + R_SHOWN(a5)
	lea G_RECT(a5),a0
	move.w #80,(a0)+
	move.w #12,(a0)+
	move.w #110,(a0)+
	move.w #62,(a0)
	move.l a3,-(sp)
	move.w #3,-(sp)
	clr.w -(sp)				| userItem
	pea other_item(pc)
	pea G_RECT(a5)
	.word _SetDItem
	move.l (a4),a0
	moveq #0,d0
	move.w 2+28+6(a0),d0
	move.l d0,G_RECORD + R_SETRECT(a5)
	lea other_item(pc),a1
	cmp.l 2+28(a0),a1
	seq d0
	and.l #1,d0
	move.l d0,G_RECORD + R_SETPROC(a5)
	move.l a3,-(sp)				| another kind: the type goes into the list with the handle
	move.w #3,-(sp)
	move.w #136,-(sp)			| statText, disabled
	move.l G_LABEL(a5),-(sp)
	pea G_RECT(a5)
	.word _SetDItem
	moveq #3,d5
	bsr get_item
	moveq #0,d0
	move.l G_HANDLE(a5),d1
	cmp.l G_LABEL(a5),d1
	bne 1f
	move.w G_TYPE(a5),d0
1:	move.l d0,G_RECORD + R_SETKIND(a5)
	move.l a3,-(sp)				| the first procedure again
	move.w #3,-(sp)
	clr.w -(sp)
	pea user_item(pc)
	pea G_RECT(a5)
	.word _SetDItem

	move.l (a4),a0				| the list says six items, its handle holds three
	move.w #6,(a0)
	clr.l G_CALLS(a5)
	move.l a3,-(sp)
	.word _DrawDialog
	move.l G_CALLS(a5),G_RECORD + R_BADCOUNT(a5)
	move.l (a4),a0
	move.w #4,(a0)

	move.l a2,a0				| the block holds a WindowRecord only; the fields are still behind it
	move.l #156,d0
	.word _SetPtrSize
	move.l a2,a0
	.word _GetPtrSize
	move.l d0,G_RECORD + R_PTRSIZE(a5)
	clr.l G_CALLS(a5)
	move.l a3,-(sp)
	.word _DrawDialog
	move.l G_CALLS(a5),G_RECORD + R_SHORT(a5)
	move.w #135,108(a2)			| a plain window of the program's own kind
	bsr key_event
	bsr select
	move.l d0,G_RECORD + R_PLAIN(a5)
	move.w #2,108(a2)

	move.l a2,a0
	move.l #170,d0
	.word _SetPtrSize
	move.w #1,G_CLOSE(a5)			| the user item procedure closes the window during the call
	move.l a3,-(sp)
	.word _DrawDialog
	move.l a3,-(sp)				| no window any more: nothing happens
	.word _DrawDialog
	moveq #1,d0
	move.l d0,G_RECORD + R_GONE(a5)
	moveq #1,d0
	move.l d0,G_RECORD + R_DONE(a5)
	bsr write_result
	.word _ExitToShell

| a keyDown event with the character x, in G_EVENT
key_event:
	lea G_EVENT(a5),a0
	move.w #3,(a0)+				| keyDown
	move.l #0x0778,(a0)+			| key code and character
	clr.l (a0)+
	clr.l (a0)+
	clr.w (a0)
	rts

| DialogSelect of G_EVENT: d0 = the item hit, 0 when it answered false or named another dialog
select:
	clr.w G_HIT(a5)
	clr.l G_DIALOG(a5)
	clr.w -(sp)
	pea G_EVENT(a5)
	pea G_DIALOG(a5)
	pea G_HIT(a5)
	.word _DialogSelect
	moveq #0,d0
	tst.b (sp)+
	beq 1f
	cmp.l G_DIALOG(a5),a3
	bne 1f
	move.w G_HIT(a5),d0
1:	rts

| GetDialogItem of the item d5
get_item:
	clr.l G_HANDLE(a5)
	move.l a3,-(sp)
	move.w d5,-(sp)
	pea G_TYPE(a5)
	pea G_HANDLE(a5)
	pea G_RECT(a5)
	.word _GetDItem
	rts

| d0 = 1 if the port has a black pixel in the rectangle of 20 lines from d5, from 10 to 119 across
any_black:
	moveq #0,d7
	move.w d5,d4
	add.w #20,d4
1:	move.w #10,d6
2:	clr.w -(sp)
	move.w d6,-(sp)
	move.w d5,-(sp)
	.word _GetPixel
	tst.b (sp)+
	beq 3f
	moveq #1,d7
3:	addq.w #1,d6
	cmp.w #120,d6
	blt 2b
	addq.w #1,d5
	cmp.w d4,d5
	blt 1b
	move.l d7,d0
	rts

| a second user item procedure, which does nothing
other_item:
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| PROCEDURE (theWindow: WindowPtr; itemNo: INTEGER)
user_item:
	addq.l #1,G_CALLS(a5)
	moveq #0,d0
	move.w 4(sp),d0
	move.l d0,G_RECORD + R_USERITEM(a5)
	cmp.l 6(sp),a3
	seq d0
	and.l #1,d0
	move.l d0,G_RECORD + R_USERWIN(a5)
	movem.l d5/a0,-(sp)
	tst.w G_CLOSE(a5)
	beq 1f
	move.l a3,-(sp)
	.word _CloseWindow
	bra 2f
1:	moveq #4,d5				| the procedure asks about its own dialog and sets a text
	bsr get_item
	moveq #1,d5
	bsr get_item
	move.l G_HANDLE(a5),-(sp)
	pea label(pc)
	.word _SetIText
2:	movem.l (sp)+,d5/a0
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
result_name:	.byte 14
	.ascii "DLGREC1.result"
label:	.byte 5
	.ascii "MMMMM"
title:	.byte 1
	.ascii "T"
	.even
list:	.word 4
	.long 0
	.word 10, 10, 30, 120
	.byte 136, 0				| statText + itemDisable
	.long 0
	.word 40, 10, 60, 120
	.byte 16, 0				| editText
	.long 0
	.word 80, 10, 110, 60
	.byte 0, 0				| userItem
	.long 0
	.word 80, 130, 100, 220
	.byte 4, 0				| button
	.long 0
	.word 125, 10, 145, 120
	.byte 136, 0				| statText + itemDisable
	.set LIST_SIZE, . - list
