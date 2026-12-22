| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the stale TextEdit selection fixture tesel1: a program that keeps one edit record for several fields gives it the next field's text by
| storing hText and teLength in the record (Inside Macintosh: Text, chapter 2, "The TERec"), and only then calls TESetSelect. Until then selStart and
| selEnd are those of the previous text, past the end of the new one, and TESetJust and TECalText must still return. The record of the calls that
| returned goes to the file "TESEL1.result".
	.include "tesel1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	clr.l (a0)
	clr.l 4(a0)
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	pea G_PORT(a5)
	.word _OpenPort

	subq.l #4,sp
	pea rect(pc)
	pea rect(pc)
	.word _TENew
	move.l (sp)+,a2			| a2: the edit record's handle
	pea text(pc)
	move.l #3,-(sp)
	move.l a2,-(sp)
	.word _TESetText
	move.l #3,-(sp)
	move.l #3,-(sp)
	move.l a2,-(sp)
	.word _TESetSelect
	move.w #1,G_RECORD + R_STAGE(a5)

	| the next field's text, which is empty
	moveq #0,d0
	.word _NewHandle
	move.l (a2),a1
	move.l a0,TE_HTEXT(a1)
	clr.w TE_TELENGTH(a1)
	bsr save

	move.w #1,-(sp)			| teCenter
	move.l a2,-(sp)
	.word _TESetJust
	move.w #2,G_RECORD + R_STAGE(a5)
	bsr save
	move.l a2,-(sp)
	.word _TECalText
	move.w #3,G_RECORD + R_STAGE(a5)
	move.l (a2),a1
	move.w TE_NLINES(a1),G_RECORD + R_NLINES(a5)
	bsr save
	.word _ExitToShell

save:
	movem.l d0-d2/a0-a2,-(sp)
	bsr write_result
	movem.l (sp)+,d0-d2/a0-a2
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
rect:		.word 40, 20, 60, 200
text:		.ascii "abc"
	.even
result_name:	.byte 13
	.ascii "TESEL1.result"
