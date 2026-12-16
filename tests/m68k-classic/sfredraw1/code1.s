| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the sfredraw1 fixture: SFPGetFile with a modal filter procedure that, with the null events the dialog gets, acts as the user does: it turns two null
| events into a click and a second click (a double click) on the first row of the file list, which is a folder, and then presses Cancel. Before the click and after the
| folder was opened it creates a marker file ("SFREDRAW1.m0", "SFREDRAW1.m2") and waits two seconds, in which run.sh takes a screenshot of the window system: the
| list has to be on the screen after the folder was opened as it was before (the dialog draws the list with the clip region set to its box and has to give the
| port's clip back, or what is drawn next is clipped away). Writes the record to "SFREDRAW1.result".
	.include "sfredraw1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_STATE(a5)
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,G_START(a5)
	bsr clear_pb				| the folder "sfdir" next to the program (run.sh made it, with the folders sfsub and sfsub/sfsubsub): the dialog starts there
	lea dir_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	moveq #9,d0				| HFSDispatch: GetCatInfo
	.word _HFSDispatch
	move.l G_PB + 48(a5),0x398.w		| CurDirStore: its directory ID
	move.w G_PB + 22(a5),d0
	neg.w d0
	move.w d0,0x214.w			| SFSaveDisk: the negated volume reference number
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	lea G_TYPES(a5),a0
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+
	lea G_SFR(a5),a0
	moveq #72 / 4 - 1,d0
2:	clr.l (a0)+
	dbra d0,2b
	move.l #0x00500060,-(sp)		| where
	pea prompt(pc)
	clr.l -(sp)				| fileFilter: NIL
	move.w #-1,-(sp)			| numTypes: all
	pea G_TYPES(a5)
	clr.l -(sp)				| dlgHook: NIL
	pea G_SFR(a5)
	move.w #-4000,-(sp)			| dlgID
	pea filter(pc)
	move.w #SEL_SFPGETFILE,-(sp)
	.word _Pack3
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD(a5)
	move.w G_STATE(a5),G_RECORD + R_STATE(a5)
	bsr write_result
	.word _ExitToShell

| FUNCTION filter (theDialog: DialogPtr; VAR theEvent: EventRecord; VAR itemHit: INTEGER): BOOLEAN
filter:
	link a6,#-2
	movem.l d2-d7/a2-a4,-(sp)
	move.l 8(a6),a3				| itemHit
	move.l 12(a6),a2			| the event
	move.l 16(a6),a4			| the dialog
	clr.w 20(a6)				| FALSE
	tst.w (a2)
	bne filter_out				| only the null events
	move.w G_STATE(a5),-2(a6)		| the state is kept in the frame: the traps do not keep D0 to D2
	addq.w #1,G_STATE(a5)
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	sub.l G_START(a5),d0
	cmp.l #900,d0				| 15 seconds without the dialog going on: press Cancel
	bls 5f
	move.w #ITEM_CANCEL,(a3)
	move.w #0x0100,20(a6)
	bra filter_out
5:	move.l a4,-(sp)
	.word _SetPort
	tst.w -2(a6)
	beq state0
	cmp.w #1,-2(a6)
	beq state1
	cmp.w #2,-2(a6)
	beq state2
	bra filter_out

state0:						| the dialog as drawn first, then the first click
	lea mark0(pc),a0
	bsr mark
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,G_WHEN(a5)
	move.l G_WHEN(a5),6(a2)
	bsr click
	bra filter_out

state1:						| after the click and the redraw: the clip; the second click, within the double click time
	move.l G_WHEN(a5),d0
	addq.l #1,d0
	move.l d0,6(a2)
	bsr click
	bra filter_out

state2:						| the folder was opened and drawn: the clip, then Cancel
	lea mark2(pc),a0
	bsr mark
	move.w #ITEM_CANCEL,(a3)
	move.w #0x0100,20(a6)			| TRUE
filter_out:
	movem.l (sp)+,d2-d7/a2-a4
	unlk a6
	move.l (sp)+,a0
	add.w #12,sp
	jmp (a0)

| item d3 of the dialog a4: its box in G_BOX
item_box:
	move.l a4,-(sp)
	move.w d3,-(sp)
	pea G_TYPE(a5)
	pea G_H(a5)
	pea G_BOX(a5)
	.word _GetDialogItem
	rts

| the event a2 becomes a click on the first row of the file list
click:
	moveq #ITEM_LIST,d3
	bsr item_box
	move.w G_BOX(a5),d0			| top
	add.w #7,d0
	move.w d0,G_PT(a5)
	move.w G_BOX + 2(a5),d0			| left
	add.w #20,d0
	move.w d0,G_PT + 2(a5)
	pea G_PT(a5)
	.word _LocalToGlobal
	move.w #1,(a2)				| mouseDown
	move.l G_PT(a5),10(a2)
	rts

| d0 = the width of the bounding box of the clip region of the dialog's port (a4); 0 if it has none
| creates the marker file named by a0 (a Pascal string) and waits two seconds
mark:
	move.l a0,-(sp)
	bsr clear_pb
	move.l (sp)+,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d6
	add.l #120,d6
1:	clr.l -(sp)
	.word _TickCount
	cmp.l (sp)+,d6
	bhi 1b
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
result_name:	.byte 16
	.ascii "SFREDRAW1.result"
	.even
dir_name:	.byte 5
	.ascii "sfdir"
	.even
mark0:	.byte 12
	.ascii "SFREDRAW1.m0"
	.even
mark2:	.byte 12
	.ascii "SFREDRAW1.m2"
	.even
prompt:	.byte 1
	.ascii "P"
	.even
