| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the CustomGetFile fixture: a pure 68k application that calls CustomGetFile at the point (-1,-1) with a
| dialog hook and the reply as the hook's data pointer. The hook records what the reply says on its first call and on the null events (the folder
| shown, and the selected item), and tells the harness (a record file) that the dialog is up. The harness takes a screenshot, selects an entry
| by pressing the Down arrow and cancels the dialog.
	.include "sf3.inc"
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


	| CustomGetFile(NIL, -1, NIL, @reply, 0, (-1,-1), hook, NIL, NIL, NIL, @reply)
	lea G_REPLY(a5),a0
	moveq #SFR_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	clr.l -(sp)
	move.w #-1,-(sp)
	clr.l -(sp)
	pea G_REPLY(a5)
	clr.w -(sp)
	move.l #0xFFFFFFFF,-(sp)
	pea hook(pc)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	pea G_REPLY(a5)
	move.w #SEL_CUSTOMGETFILE,-(sp)
	.word _Pack3
	moveq #0,d0
	move.b G_REPLY + SFR_GOOD(a5),d0
	move.w d0,G_RECORD + R_GOOD(a5)
	move.w #2,G_RECORD + R_STEP(a5)
	bsr write_result
	.word _ExitToShell

| FUNCTION hook(item: INTEGER; theDialog: DialogPtr; yourData: Ptr): INTEGER of CustomGetFile. On entry: the return address, yourData, theDialog,
| item, the result space. yourData is the reply.
hook:
	move.l 4(sp),a0			| the reply
	move.w 12(sp),d0		| item
	cmp.w #-1,d0
	bne 2f
	move.w SFR_FILE(a0),G_RECORD + R_FVREF(a5)
	move.l SFR_FILE + 2(a0),G_RECORD + R_FPARID(a5)
	move.b SFR_FILE + 6(a0),G_RECORD + R_FLEN(a5)
	move.b SFR_ISFOLDER(a0),G_RECORD + R_FISDIR(a5)
	bra 5f
2:	cmp.w #100,d0			| the null event
	bne 5f
	move.b SFR_FILE + 6(a0),G_RECORD + R_SLEN(a5)
	move.b SFR_ISFOLDER(a0),G_RECORD + R_SISDIR(a5)
	lea SFR_FILE + 6(a0),a1
	lea G_RECORD + R_SNAME(a5),a2
	moveq #0,d1
	move.b (a1),d1
	cmp.b #31,d1
	bls 3f
	moveq #31,d1
3:	move.b d1,(a2)+
	addq.l #1,a1
	bra 4f
6:	move.b (a1)+,(a2)+
4:	dbra d1,6b
	addq.w #1,G_NULLS(a5)
	cmp.w #1,G_NULLS(a5)
	bne 5f
	move.w #1,G_RECORD + R_STEP(a5)		| the dialog is up (first null event): tell the harness
	movem.l d0/a0,-(sp)
	bsr write_result
	movem.l (sp)+,d0/a0
5:	move.w d0,14(sp)		| the item, as the package gets it back
	move.l (sp)+,a0
	lea 10(sp),sp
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
	.ascii "SF3.result"
	.even
