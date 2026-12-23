| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window-storage BitMap fixture: a pure 68k application makes a window in its own storage and copies a black block into
| it with CopyBits, naming the destination by the portBits of the window (the BitMap of the current port, as w^.portBits). The copy is
| one into the port: the clipRgn of the port limits it, and a bits procedure in the port's grafProcs is called for it in place of
| StdBits (Inside Macintosh: Imaging With QuickDraw, "CopyBits" and "Customizing QuickDraw Operations").
| Writes the result record to the file "WSTORBITS1.result" and calls _ExitToShell.
	.include "wstorbits1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_BITSCALLS(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| the black block: 8 rows of 16 pixels
	lea G_PIX(a5),a0
	moveq #3,d0
2:	move.l #0xFFFFFFFF,(a0)+
	dbra d0,2b
	lea G_PIX(a5),a0
	move.l a0,G_OFF(a5)
	move.w #2,G_OFF + 4(a5)
	clr.l G_OFF + 6(a5)
	move.w #8,G_OFF + 10(a5)
	move.w #16,G_OFF + 12(a5)

	| w = NewWindow(@storage, bounds, title, visible, documentProc, in front, no go-away box, 0)
	clr.l -(sp)
	pea G_WREC(a5)
	pea bounds(pc)
	pea title(pc)
	move.b #1,-(sp)
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WIN(a5)
	beq done
	lea G_WREC(a5),a0
	cmp.l G_WIN(a5),a0
	bne 3f
	move.w #1,G_RECORD + R_STORAGE(a5)
3:
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	pea whole(pc)
	.word _EraseRect

	| the clipRgn covers the upper half of the block
	pea halfclip(pc)
	.word _ClipRect
	pea G_OFF(a5)
	move.l G_WIN(a5),a0
	pea PORTBITS(a0)
	pea srcrect(pc)
	pea dst1(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	clr.w -(sp)
	move.w #12,-(sp)
	move.w #12,-(sp)
	.word _GetPixel
	move.b (sp)+,d0
	beq 4f
	move.w #1,G_RECORD + R_INSIDE(a5)
4:	clr.w -(sp)
	move.w #12,-(sp)
	move.w #16,-(sp)
	.word _GetPixel
	move.b (sp)+,d0
	beq 5f
	move.w #1,G_RECORD + R_OUTSIDE(a5)
5:
	pea whole(pc)
	.word _ClipRect

	| the port's grafProcs (the port GetPort gives) gets a record whose bits procedure counts its calls and draws nothing
	pea G_GOT(a5)
	.word _GetPort
	pea G_PROCS(a5)
	.word _SetStdProcs
	lea myBits(pc),a0
	move.l a0,G_PROCS + P_BITS(a5)
	move.l G_GOT(a5),a1
	lea G_PROCS(a5),a0
	move.l a0,GRAFPROCS(a1)
	pea G_OFF(a5)
	move.l G_WIN(a5),a0
	pea PORTBITS(a0)
	pea srcrect(pc)
	pea dst2(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	move.w G_BITSCALLS(a5),G_RECORD + R_BITSCALLS(a5)
	move.l G_GOT(a5),a1
	clr.l GRAFPROCS(a1)
	clr.w -(sp)
	move.w #44,-(sp)
	move.w #44,-(sp)
	.word _GetPixel
	move.b (sp)+,d0
	beq 6f
	move.w #1,G_RECORD + R_DRAWN(a5)
6:
	move.w #1,G_RECORD + R_DONE(a5)
	move.l G_WIN(a5),-(sp)
	.word _CloseWindow
done:
	bsr write_result
	.word _ExitToShell

| PROCEDURE myBits(VAR srcBits: BitMap; VAR srcRect, dstRect: Rect; mode: INTEGER; maskRgn: RgnHandle): counts the call
myBits:
	addq.w #1,G_BITSCALLS(a5)
	move.l (sp)+,a0
	lea 18(sp),sp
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
bounds:		.word 60, 60, 260, 360
whole:		.word 0, 0, 200, 300
halfclip:	.word 0, 0, 14, 300
srcrect:	.word 0, 0, 8, 16
dst1:		.word 10, 10, 18, 26
dst2:		.word 40, 40, 48, 56
title:		.byte 4
		.ascii "Test"
	.even
result_name:	.byte 17
	.ascii "WSTORBITS1.result"
