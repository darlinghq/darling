| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Standard File dialog hook fixture: a pure 68k application that asks for a folder with SFGetFile and a dialog hook, as a
| program that lets the user choose the folder the dialog shows does. The hook enables the Open button with HiliteControl on its first
| call, and answers the items it is given as they are. The user presses Open (Return) with nothing selected. The application writes what
| the hook saw and what the package answered to the file "SF2.result" before the dialog (so that a harness knows when to answer) and at the end.
	.include "sf2.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_HOOK(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| the type list: 'ZZZZ', which no file has, so that the list is empty and nothing is selected
	lea G_TYPES(a5),a0
	move.l #0x5A5A5A5A,(a0)+
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+

	| SFGetFile(where, prompt, NIL, 1, types, hook, @reply)
	move.w #1,G_RECORD + R_STEP(a5)
	bsr write_result
	bsr clear_sfr
	move.l #0x00500060,-(sp)
	pea prompt(pc)
	clr.l -(sp)
	move.w #1,-(sp)
	pea G_TYPES(a5)
	pea hook(pc)
	pea G_SFR(a5)
	move.w #SEL_SFGETFILE,-(sp)
	.word _Pack3
	move.w G_HOOK(a5),G_RECORD + R_HOOK(a5)
	move.b G_SFR(a5),d0
	andi.w #1,d0
	move.w d0,G_RECORD + R_GOOD(a5)
	move.w G_SFR + 6(a5),G_RECORD + R_VREF(a5)
	lea G_SFR + 10(a5),a0		| fName
	lea G_RECORD + R_NAME(a5),a1
	bsr copy_name
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

clear_sfr:
	lea G_SFR(a5),a0
	moveq #72 / 4 - 1,d0
1:	move.l #0x7F7F7F7F,(a0)+
	dbra d0,1b
	move.w #0x7F7F,(a0)
	rts

| copy_name: the Pascal string at a0 (at most 31 characters) to a1, in 32 bytes
copy_name:
	moveq #0,d0
	move.b (a0),d0
	cmp.b #31,d0
	bls 1f
	moveq #31,d0
1:	move.b d0,(a1)+
	addq.l #1,a0
	bra 3f
2:	move.b (a0)+,(a1)+
3:	dbra d0,2b
	rts

| FUNCTION hook(item: INTEGER; theDialog: DialogPtr): INTEGER of SFGetFile. On entry: the return address, theDialog, item, the result space.
| On its first call (-1) it enables the Open button (item 1) with GetDItem and HiliteControl(handle, 0). The item it is passed it answers as it is.
hook:
	move.w 8(sp),d0			| item
	cmp.w #-1,d0
	bne 2f
	or.w #1,G_HOOK(a5)
	move.l 4(sp),-(sp)		| GetDItem(theDialog, 1, @type, @handle, @box)
	move.w #1,-(sp)
	pea G_HTYPE(a5)
	pea G_HITEM(a5)
	pea G_HBOX(a5)
	.word _GetDItem
	move.l G_HITEM(a5),-(sp)	| HiliteControl(handle, 0)
	clr.w -(sp)
	.word _HiliteControl
	bra 5f
2:	cmp.w #-2,d0
	bne 3f
	or.w #2,G_HOOK(a5)
	bra 5f
3:	cmp.w #1,d0
	bne 4f
	or.w #4,G_HOOK(a5)
	bra 5f
4:	cmp.w #100,d0			| the null event is not an item the user chose
	beq 5f
	or.w #8,G_HOOK(a5)
5:	move.w d0,10(sp)		| the item, as the package gets it back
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
result_name:	.byte 10
	.ascii "SF2.result"
	.even
prompt:	.byte 7
	.ascii "Ignored"
	.even
