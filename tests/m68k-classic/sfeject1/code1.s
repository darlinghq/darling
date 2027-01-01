| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Standard File eject fixture: a pure 68k application that calls SFGetFile with a dialog hook, in a folder whose list is one
| file longer than fits, and with one floppy disk attached. The hook acts at three null events: with the startup volume shown it reads the
| Eject button's hilite state and samples the scroll bar's pixels, and returns the Drive button; with the disk shown it reads the state and
| asks whether drive 1 has a volume, and returns the Eject button; after that it reads both again and returns Cancel. The answers are written to
| "SFEJECT1.result".
	.include "sfeject1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_PHASE(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	lea G_TYPES(a5),a0
	move.l #0x54455854,(a0)+
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+

	| SFGetFile(where, prompt, NIL, 1, types, hook, @reply)
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt1(pc)
	clr.l -(sp)
	move.w #1,-(sp)
	pea G_TYPES(a5)
	pea hook(pc)
	pea G_SFR(a5)
	move.w #SEL_SFGETFILE,-(sp)
	.word _Pack3

	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| FUNCTION hook(item: INTEGER; theDialog: DialogPtr): INTEGER. On entry: the return address, theDialog, item, the result space.
hook:
	link a6,#0
	movem.l d3-d7/a2,-(sp)
	move.w 12(a6),d3		| item
	cmp.w #HOOK_NULL,d3
	bne 9f
	move.l 8(a6),-(sp)
	.word _SetPort
	move.w G_PHASE(a5),d4
	cmp.w #3,d4
	bcc 9f
	addq.w #1,G_PHASE(a5)
	move.w G_PHASE(a5),G_RECORD + R_PHASES(a5)
	moveq #ITEM_EJECT,d0
	bsr get_item
	move.l G_HANDLE(a5),a0
	move.l (a0),a0
	moveq #0,d5
	move.b CONTRL_HILITE(a0),d5
	tst.w d4
	bne 2f
	move.w d5,G_RECORD + R_EJECT_START(a5)
	bsr sample
	moveq #ITEM_DRIVE,d3
	bra 9f
2:	cmp.w #1,d4
	bne 3f
	move.w d5,G_RECORD + R_EJECT_FLOPPY(a5)
	bsr drive_info
	move.w d0,G_RECORD + R_DRIVE_BEFORE(a5)
	moveq #ITEM_EJECT,d3
	bra 9f
3:	move.w d5,G_RECORD + R_EJECT_AFTER(a5)
	bsr drive_info
	move.w d0,G_RECORD + R_DRIVE_AFTER(a5)
	moveq #ITEM_CANCEL,d3
9:	move.w d3,14(a6)		| the item, as the package gets it back
	movem.l (sp)+,d3-d7/a2
	unlk a6
	move.l (sp)+,a0
	addq.l #6,sp
	jmp (a0)

| GetDItem(theDialog, item d0, kind, handle, box)
get_item:
	move.l 8(a6),-(sp)
	move.w d0,-(sp)
	pea G_KIND(a5)
	pea G_HANDLE(a5)
	pea G_BOX(a5)
	.word _GetDItem
	rts

| Counts the dark pixels of a grid inside the scroll bar
sample:
	moveq #ITEM_SCROLL,d0
	bsr get_item
	move.w G_BOX + 0(a5),d6		| v
	addq.w #2,d6
1:	move.w G_BOX + 2(a5),d7		| h
	addq.w #2,d7
2:	subq.l #2,sp			| the result: BOOLEAN
	move.w d7,-(sp)
	move.w d6,-(sp)
	.word _GetPixel
	tst.b (sp)+
	beq 3f
	addq.w #1,G_RECORD + R_DARK(a5)
3:	addq.w #1,G_RECORD + R_SAMPLES(a5)
	addq.w #2,d7
	move.w G_BOX + 6(a5),d0
	subq.w #1,d0
	cmp.w d0,d7
	blt 2b
	addq.w #3,d6
	move.w G_BOX + 4(a5),d0
	subq.w #1,d0
	cmp.w d0,d6
	blt 1b
	rts

| PBHGetVInfo of the volume in drive 1: d0 is its result
drive_info:
	bsr clear_pb
	move.w #1,G_PB + IO_VREFNUM(a5)
	lea G_PB(a5),a0
	.word _HGetVInfo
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

clear_sfr:
	lea G_SFR(a5),a0
	moveq #74 / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	rts

	.even
result_name:	.byte 15
	.ascii "SFEJECT1.result"
	.even
prompt1:	.byte 7
	.ascii "Ignored"
	.even
