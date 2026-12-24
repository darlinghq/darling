| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window-storage port fixture: a pure 68k application makes a window in its own storage, which is the window record and so
| the window's GrafPort (Inside Macintosh: Macintosh Toolbox Essentials, "NewWindow" and "The Window Record"). It sets the window as the
| port and checks that GetPort and the thePort global give the storage back (Imaging With QuickDraw, "SetPort", "GetPort"); it stores a
| QDProcs record into the grafProcs of the storage and checks that CopyBits into the port calls its bits procedure ("Customizing QuickDraw
| Operations"), that the field keeps the record, and that clearing the field brings StdBits back; and it stores a pen location into the
| storage and reads it with GetPen.
| Writes the result record to the file "WSTORPORT1.result" and calls _ExitToShell.
	.include "wstorport1.inc"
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
	| SetPort(w); GetPort(got): got = w, and thePort = w
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	pea G_GOT(a5)
	.word _GetPort
	move.l G_GOT(a5),d0
	cmp.l G_WIN(a5),d0
	bne 4f
	move.w #1,G_RECORD + R_GETPORT(a5)
4:	move.l G_QD_THEPORT(a5),d0
	cmp.l G_WIN(a5),d0
	bne 5f
	move.w #1,G_RECORD + R_THEPORT(a5)
5:
	pea whole(pc)
	.word _EraseRect

	| w^.grafProcs := @procs, a record whose bits procedure counts its calls and draws nothing
	pea G_PROCS(a5)
	.word _SetStdProcs
	lea myBits(pc),a0
	move.l a0,G_PROCS + P_BITS(a5)
	move.l G_WIN(a5),a1
	lea G_PROCS(a5),a0
	move.l a0,GRAFPROCS(a1)
	pea G_OFF(a5)
	move.l G_WIN(a5),a0
	pea PORTBITS(a0)
	pea srcrect(pc)
	pea dst1(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	move.w G_BITSCALLS(a5),G_RECORD + R_BITSCALLS(a5)
	move.l G_WIN(a5),a1
	lea G_PROCS(a5),a0
	cmp.l GRAFPROCS(a1),a0
	bne 6f
	move.w #1,G_RECORD + R_KEPT(a5)
6:
	| w^.grafProcs := NIL: the copy is StdBits's again
	clr.w G_BITSCALLS(a5)
	move.l G_WIN(a5),a1
	clr.l GRAFPROCS(a1)
	pea G_OFF(a5)
	move.l G_WIN(a5),a0
	pea PORTBITS(a0)
	pea srcrect(pc)
	pea dst2(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	move.w G_BITSCALLS(a5),G_RECORD + R_CLEARED(a5)
	clr.w -(sp)
	move.w #44,-(sp)
	move.w #44,-(sp)
	.word _GetPixel
	move.b (sp)+,d0
	beq 7f
	move.w #1,G_RECORD + R_DRAWN(a5)
7:
	| w^.pnLoc := (20, 30); GetPen gives it
	move.l G_WIN(a5),a1
	move.w #20,PNLOC(a1)
	move.w #30,PNLOC + 2(a1)
	pea G_PEN(a5)
	.word _GetPen
	cmp.w #20,G_PEN(a5)
	bne 8f
	cmp.w #30,G_PEN + 2(a5)
	bne 8f
	move.w #1,G_RECORD + R_PEN(a5)
8:
	| w^.portRect := (0, 0, 240, 340): the window takes the new size, so its visible region (empty of other windows) grows to the
	| new rectangle, and the rectangle stays what was stored
	move.l G_WIN(a5),a1
	move.w #240,PORTRECT + 4(a1)
	move.w #340,PORTRECT + 6(a1)
	pea G_PEN(a5)
	.word _GetPort
	move.l G_WIN(a5),a1
	cmp.w #240,PORTRECT + 4(a1)
	bne 9f
	cmp.w #340,PORTRECT + 6(a1)
	bne 9f
	move.l VISRGN(a1),a0
	move.l (a0),a0
	cmp.w #240,2 + 4(a0)
	bne 9f
	cmp.w #340,2 + 6(a0)
	bne 9f
	move.w #1,G_RECORD + R_SIZED(a5)
9:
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
srcrect:	.word 0, 0, 8, 16
dst1:		.word 10, 10, 18, 26
dst2:		.word 40, 40, 48, 56
title:		.byte 4
		.ascii "Test"
	.even
result_name:	.byte 17
	.ascii "WSTORPORT1.result"
