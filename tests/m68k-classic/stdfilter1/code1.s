| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the standard filter fixture: a pure 68k application that asks for the standard filter procedure (GetStdFilterProc), calls it itself
| with a Return key and with a letter, and passes it to ModalDialog with a Return key posted; what it saw goes to "SFP1.result" in its folder.
	.include "stdfilter1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	clr.l -(sp)			| the dialog
	move.w #128,-(sp)
	clr.l -(sp)			| no storage of its own
	move.l #-1,-(sp)		| in front
	.word _GetNewDialog
	move.l (sp)+,G_DIALOG(a5)

	clr.w -(sp)
	move.l G_DIALOG(a5),-(sp)
	move.w #1,-(sp)
	move.w #SEL_SET_DEFAULT_ITEM,d0
	.word _DialogDispatch
	addq.l #2,sp

	clr.l G_PROC(a5)
	clr.w -(sp)
	pea G_PROC(a5)
	move.w #SEL_GET_STD_FILTER,d0
	.word _DialogDispatch
	move.w (sp)+,G_RECORD + R_ERR(a5)
	move.l G_PROC(a5),G_RECORD + R_PROC(a5)
	beq 9f

	move.w #13,d1			| Return
	lea G_RECORD + R_RETURN(a5),a2
	bsr filter_key
	move.w G_ITEM(a5),G_RECORD + R_RETURN_ITEM(a5)

	move.w #'a',d1
	lea G_RECORD + R_LETTER(a5),a2
	bsr filter_key

	move.w #KEY_DOWN,a0
	moveq #13,d0
	.word _PostEvent
	clr.w G_ITEM(a5)
	move.l G_PROC(a5),-(sp)
	pea G_ITEM(a5)
	.word _ModalDialog
	move.w G_ITEM(a5),G_RECORD + R_MODAL_ITEM(a5)

9:	bsr write_result
	.word _ExitToShell

| Calls the standard filter procedure with a keyDown event of the character d1; its Boolean result goes to (a2)
filter_key:
	lea G_EVENT(a5),a0
	moveq #16 / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.w #KEY_DOWN,G_EVENT(a5)
	move.w d1,G_EVENT + 4(a5)	| the low word of the message
	clr.w G_ITEM(a5)
	clr.w -(sp)
	move.l G_DIALOG(a5),-(sp)
	pea G_EVENT(a5)
	pea G_ITEM(a5)
	move.l G_PROC(a5),a0
	jsr (a0)
	move.b (sp)+,(a2)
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
result_name:	.byte 11
	.ascii "SFP1.result"
