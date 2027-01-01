| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the sfname1 fixture: SFPGetFile in a folder whose name is wider than the box that shows it (31 capital W). With the first null event the dialog gets, the
| modal filter procedure looks with GetPixel at the dialog's own pixels, inside the box of the name (item 4) and in the strip to the right of it, where the standard
| dialog has nothing, and presses Cancel. The name has to be shortened to the box: ink inside, none outside. Writes the record to "SFNAME1.result".
	.include "sfname1.inc"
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
	bra filter_out

state0:						| the dialog as drawn: the ink inside the box of the name and to the right of it, then Cancel
	moveq #ITEM_DIR,d3
	bsr item_box
	move.w G_BOX + 2(a5),d5			| inside: from left + 2 to right - 2
	addq.w #2,d5
	move.w G_BOX + 6(a5),d6
	subq.w #2,d6
	bsr count_ink
	move.w d4,G_RECORD + R_INSIDE(a5)
	move.w G_BOX + 6(a5),d5			| outside: from right + 3 to right + 63
	addq.w #3,d5
	move.w d5,d6
	add.w #60,d6
	bsr count_ink
	move.w d4,G_RECORD + R_OUTSIDE(a5)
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

| d4 = the number of black pixels at every column from d5 to d6 (exclusive) in the rows of G_BOX without its frame; uses d3 and d7
count_ink:
	moveq #0,d4
	move.w G_BOX(a5),d7
	addq.w #2,d7
1:	move.w d5,d3
2:	clr.w -(sp)
	move.w d3,-(sp)
	move.w d7,-(sp)
	.word _GetPixel
	tst.b (sp)+
	beq 3f
	addq.w #1,d4
3:	addq.w #1,d3
	cmp.w d6,d3
	blt 2b
	addq.w #1,d7
	move.w G_BOX + 4(a5),d0
	subq.w #2,d0
	cmp.w d0,d7
	blt 1b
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
	.ascii "SFNAME1.result"
	.even
dir_name:	.byte 31
	.ascii "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"
	.even
prompt:	.byte 1
	.ascii "P"
	.even
