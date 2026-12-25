| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the moved color port fixture: a pure 68k application opens a CGrafPort in its own storage (OpenCPort: its pixel map is the
| screen's), gives it a size (PortSize), moves it on the screen (MovePortTo) and copies a black and a white 16 x 16 bitmap into it with
| CopyBits, naming the port's portBits as the destination. The port's local (0, 0) is the global point it was moved to, so the bits land
| there and not at the top left of the screen (Inside Macintosh: Imaging With QuickDraw, "MovePortTo", "CopyBits").
| Writes the result record to the file "CPORTMOVE1.result" and calls _ExitToShell.
	.include "cportmove1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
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

	| the main device's pixels, for reading back what was drawn
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	move.l (a0),G_BASE(a5)
	move.w PM_ROWBYTES(a0),d0
	and.w #0x3FFF,d0
	move.w d0,G_ROWBYTES(a5)
	move.w PM_PIXELSIZE(a0),G_DEPTH(a5)
	move.w PM_PIXELSIZE(a0),G_RECORD + R_DEPTH(a5)

	| OpenCPort(@port); PortSize(64, 32); MovePortTo(48, 74); SetOrigin(0, 0)
	pea G_PORT(a5)
	.word _OpenCPort
	move.w #PORT_WIDTH,-(sp)
	move.w #PORT_HEIGHT,-(sp)
	.word _PortSize
	move.w #PORT_LEFT,-(sp)
	move.w #PORT_TOP,-(sp)
	.word _MovePortTo
	clr.w -(sp)
	clr.w -(sp)
	.word _SetOrigin
	move.l G_PORT + PORT_PIXMAP(a5),a0
	move.l (a0),a0
	move.w PM_BOUNDS(a0),G_RECORD + R_BTOP(a5)
	move.w PM_BOUNDS + 2(a0),G_RECORD + R_BLEFT(a5)
	move.w G_PORT + PORT_RECT(a5),G_RECORD + R_PRTOP(a5)
	move.w G_PORT + PORT_RECT + 2(a5),G_RECORD + R_PRLEFT(a5)

	moveq #8,d0
	moveq #8,d1
	bsr pixel
	move.l d0,G_RECORD + R_ORGBEFORE(a5)

	moveq #0,d2
	bsr copy16
	moveq #PORT_TOP + 8,d0
	moveq #PORT_LEFT + 8,d1
	bsr pixel
	move.l d0,G_RECORD + R_INWHITE(a5)
	moveq #-1,d2
	bsr copy16
	moveq #PORT_TOP + 8,d0
	moveq #PORT_LEFT + 8,d1
	bsr pixel
	move.l d0,G_RECORD + R_INBLACK(a5)
	moveq #8,d0
	moveq #8,d1
	bsr pixel
	move.l d0,G_RECORD + R_ORGAFTER(a5)

	pea G_PORT(a5)
	.word _CloseCPort
	move.w #1,G_RECORD + R_DONE(a5)
	bsr write_result
	.word _ExitToShell

| copy16: fills the 16 x 16 source with the byte d2 and copies it to the port's local (0, 0, 16, 16) with srcCopy
copy16:
	lea G_SRCDATA(a5),a0
	moveq #31,d0
1:	move.b d2,(a0)+
	dbra d0,1b
	lea G_SRCDATA(a5),a0
	move.l a0,G_SRC(a5)
	move.w #2,G_SRC + 4(a5)
	clr.l G_SRC + 6(a5)
	move.l #0x00100010,G_SRC + 10(a5)
	pea G_SRC(a5)
	pea G_PORT + PORT_PIXMAP(a5)
	pea rect16(pc)
	pea rect16(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	rts

| pixel: d0 = v, d1 = h (global, the screen's bounds starting at 0, 0) -> d0 = the value of the screen pixel there (1 to 8 bits a pixel
| from its byte, 16 and 32 bits whole)
pixel:
	move.l G_BASE(a5),a0
	mulu.w G_ROWBYTES(a5),d0
	add.l d0,a0
	move.w G_DEPTH(a5),d2
	cmp.w #16,d2
	beq 3f
	cmp.w #32,d2
	beq 4f
	mulu.w d2,d1			| the bit offset in the row
	move.l d1,d0
	lsr.l #3,d0
	add.l d0,a0
	moveq #0,d0
	move.b (a0),d0
	and.w #7,d1
	add.w d2,d1
	moveq #8,d3
	sub.w d1,d3			| shift right by 8 - depth - (offset & 7)
	lsr.w d3,d0
	moveq #1,d3
	lsl.w d2,d3
	subq.w #1,d3
	and.w d3,d0
	rts
3:	add.l d1,a0
	add.l d1,a0
	moveq #0,d0
	move.w (a0),d0
	rts
4:	lsl.l #2,d1
	add.l d1,a0
	move.l (a0),d0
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
rect16:		.word 0, 0, 16, 16
result_name:	.byte 17
	.ascii "CPORTMOVE1.result"
