| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the dlgpk1 fixture: a program that keeps its dialog resources packed (every bit of a 'DLOG', 'DITL', 'CNTL', 'PICT' and 'ICON' resource of ID
| 300 flipped) and patches the Resource Manager's check-load vector ($A0FC) with a routine that reads the packed bytes with a Read call on the file
| reference number of the map and flips them back, as a program that packs its resources has it work on a Mac. It opens the dialog with GetNewDialog and asks
| for a file with CustomGetFile and the same dialog ID; the hook cancels the dialog at its first null event. Writes the result record to "DLGPK1.result".
	.include "dlgpk1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_NULLS(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #0xFC,d0
	.word _GetOSTrapAddress
	move.l a0,G_OLD(a5)
	lea check_hook(pc),a0
	move.w #0xFC,d0
	.word _SetOSTrapAddress

	| GetNewDialog(300, NIL, -1)
	clr.l -(sp)
	move.w #RES_ID,-(sp)
	clr.l -(sp)
	move.l #-1,-(sp)
	.word _GetNewDialog
	move.l (sp)+,a3
	move.l a3,G_RECORD + R_DIALOG(a5)
	move.l a3,d0
	beq 2f
	move.l a3,a0
	bsr item_type9
	move.w d0,G_RECORD + R_TYPE9(a5)
	move.l a3,-(sp)
	.word _DisposDialog
2:
	| CustomGetFile(NIL, -1, NIL, @reply, 300, (-1,-1), hook, NIL, NIL, NIL, @reply)
	lea G_REPLY(a5),a0
	moveq #88 / 4 - 1,d0
3:	clr.l (a0)+
	dbra d0,3b
	clr.l -(sp)
	move.w #-1,-(sp)
	clr.l -(sp)
	pea G_REPLY(a5)
	move.w #RES_ID,-(sp)
	move.l #0xFFFFFFFF,-(sp)
	pea hook(pc)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	pea G_REPLY(a5)
	move.w #SEL_CUSTOMGETFILE,-(sp)
	.word _Pack3
	moveq #0,d0
	move.b G_REPLY(a5),d0
	move.w d0,G_RECORD + R_GOOD(a5)
	bsr write_result
	.word _ExitToShell

| item_type9: the type of item 9 of the dialog in a0 (GetDialogItem), in d0
item_type9:
	move.l a0,-(sp)
	move.w #9,-(sp)
	pea G_TYPE(a5)
	pea G_ITEM(a5)
	pea G_BOX(a5)
	.word _GetDialogItem
	move.w G_TYPE(a5),d0
	and.w #0x7F,d0
	rts

| FUNCTION hook(item: INTEGER; theDialog: DialogPtr; yourData: Ptr): INTEGER of CustomGetFile. On entry: the return address, yourData, theDialog,
| item, the result space. At the first call it records the type of item 9 of the dialog; the first null event answers item 2, Cancel.
hook:
	move.w 12(sp),d0
	cmp.w #-1,d0
	bne 2f
	move.l 8(sp),a0
	bsr item_type9
	move.w d0,G_RECORD + R_CTYPE9(a5)
	move.w 12(sp),d0
	bra 5f
2:	cmp.w #100,d0
	bne 5f
	moveq #2,d0
5:	move.w d0,14(sp)
	move.l (sp)+,a0
	lea 10(sp),sp
	jmp (a0)

| The routine in the $A0FC vector: A2 is the reference of the resource in the map (the ID at 0, the 3-byte offset of the data in the file after the
| attribute byte at 4, the handle at 8), A4 the handle of the map (the offset of the data in its first long, the file reference number at 20). It unpacks
| a resource of ID 300 into the empty handle and leaves it in the reference; any other resource goes to the old routine.
check_hook:
	cmp.w #RES_ID,(a2)
	beq unpack
	move.l G_OLD(a5),a1
	jmp (a1)

unpack:
	movem.l d2-d4/a3,-(sp)
	link a6,#FRAME
	addq.w #1,G_RECORD + R_HOOKS(a5)
	move.l (a4),a1
	move.l 4(a2),d1
	and.l #0x00FFFFFF,d1
	add.l (a1),d1			| the position of the length of the data
	move.l d1,d4
	moveq #4,d2
	lea -8(a6),a3
	bsr read_at
	tst.w d0
	bne hook_fail
	move.l -8(a6),d3		| the length of the data
	move.l 8(a2),a0
	move.l d3,d0
	.word _ReallocateHandle
	tst.w d0
	bne hook_fail
	move.l d4,d1
	addq.l #4,d1
	move.l d3,d2
	move.l 8(a2),a0
	move.l (a0),a3
	bsr read_at			| the bytes go into the handle's block
	tst.w d0
	bne hook_fail
	move.l 8(a2),a0
	move.l (a0),a1
	move.l d3,d2
	subq.l #1,d2
3:	not.b (a1)+			| every bit flipped back
	dbra d2,3b
	move.l 8(a2),a0
	unlk a6
	movem.l (sp)+,d2-d4/a3
	rts

hook_fail:
	unlk a6
	movem.l (sp)+,d2-d4/a3
	sub.l a0,a0
	rts

| Read d2 bytes at the position d1 of the file of the map into a3; the result in d0. The parameter block is in the frame of A6.
read_at:
	lea FRAME(a6),a0
	moveq #PB_SIZE / 4 - 1,d0
4:	clr.l (a0)+
	dbra d0,4b
	lea FRAME(a6),a0
	move.l (a4),a1
	move.w 20(a1),IO_REFNUM(a0)
	move.l a3,IO_BUFFER(a0)
	move.l d2,IO_REQCOUNT(a0)
	move.w #FS_FROM_START,IO_POSMODE(a0)
	move.l d1,IO_POSOFFSET(a0)
	.word _Read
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
result_name:	.byte 13
	.ascii "DLGPK1.result"
	.even
