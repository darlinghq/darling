| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the TextEdit alignment fixture tejust1: TESetAlignment (the trap of TESetJust) sets the alignment of an edit record and draws nothing,
| the program invalidates the view rectangle itself (Inside Macintosh: Text, chapter 2, "TESetAlignment"). A program that keeps one edit record for
| several fields moves it to the next field and sets the alignment before the line starts are calculated: a redraw then erases that field.
| The program draws the text, paints the view rectangle black, calls TESetJust and reads a pixel of the rectangle back. The record goes to the
| file "TEJUST1.result".
	.include "tejust1.inc"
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
	pea rect(pc)
	move.l a2,-(sp)
	.word _TEUpdate
	pea rect(pc)
	.word _PaintRect
	move.w #1,G_RECORD + R_STAGE(a5)
	bsr save

	move.w #1,-(sp)			| teCenter
	move.l a2,-(sp)
	.word _TESetJust
	move.w #2,G_RECORD + R_STAGE(a5)

	| a pixel right of the text, which was black before the call
	subq.l #2,sp
	move.w #PIXEL_H,-(sp)
	move.w #PIXEL_V,-(sp)
	.word _GetPixel
	moveq #0,d0
	move.b (sp)+,d0
	and.w #1,d0
	move.w d0,G_RECORD + R_PIXEL(a5)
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
result_name:	.byte 14
	.ascii "TEJUST1.result"
