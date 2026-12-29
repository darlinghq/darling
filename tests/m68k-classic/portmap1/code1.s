| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the portmap1 fixture: a pixel map of the program's own, locked, is stored in the portPixMap field of a color window's port instead of
| calling SetPortPix; PaintRect then draws into it. The map is disposed of before the port's own handle goes back into the field, a second map is disposed of while the field names it, and the port is drawn
| into again. With SIZE_FLAGS 4000 the handles' master pointers carry flag bytes. Writes the result record to "PORTMAP1.result".
	.include "portmap1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	.include "mask.inc"

	clr.l -(sp)				| the window
	clr.l -(sp)				| no storage
	pea bounds(pc)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	clr.w -(sp)				| documentProc
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,a4
	move.l a4,-(sp)
	.word _SetPort

	move.l #PIXELS_SIZE,d0			| the pixels, all white
	.word _NewHandle
	.word _HLock
	move.l (a0),d5				| the master pointer as it is, with its flag byte when the addresses have 24 bits
	move.l d5,d3
	and.l d7,d3
	move.l d3,a0
	move.w #PIXELS_SIZE / 4 - 1,d0
2:	move.l #0x00FFFFFF,(a0)+
	dbra d0,2b

	moveq #PIXMAP_SIZE,d0
	.word _NewHandle
	.word _HLock
	move.l a0,a3				| the map's handle
	move.l (a3),a0
	moveq #PIXMAP_SIZE / 2 - 1,d0
3:	clr.w (a0)+
	dbra d0,3b
	move.l (a3),a0
	move.l d5,(a0)				| baseAddr, not stripped
	move.w #0x8000 + ROW_BYTES,4(a0)
	move.l #0x00100010,10(a0)		| bounds (0,0,16,16)
	move.l #0x00480000,22(a0)		| hRes, vRes
	move.l #0x00480000,26(a0)
	move.w #16,30(a0)			| direct pixels
	move.w #32,32(a0)
	move.w #3,34(a0)
	move.w #8,36(a0)

	move.l 2(a4),d4				| the port's own handle
	move.l a3,2(a4)
	pea rect(pc)
	.word _PaintRect
	move.l d3,a0
	move.l 4 * ROW_BYTES + 16(a0),G_RECORD + R_OFFSCREEN(a5)
	move.l 12 * ROW_BYTES + 48(a0),G_RECORD + R_OUTSIDE(a5)

	move.l a3,a0
	.word _DisposeHandle
	move.l d4,2(a4)
	pea rect(pc)
	.word _PaintRect

	moveq #PIXMAP_SIZE,d0			| a second map that is gone before anything is drawn: the field names a disposed handle
	.word _NewHandle
	move.l a0,a3
	move.l a3,2(a4)
	move.l a3,a0
	.word _DisposeHandle
	pea rect(pc)
	.word _PaintRect
	move.l d4,2(a4)
	pea rect(pc)
	.word _PaintRect
	move.l #1,G_RECORD + R_DONE(a5)
	cmp.l 2(a4),d4
	bne 4f
	move.l #1,G_RECORD + R_FIELD(a5)
4:	move.l a4,-(sp)
	.word _DisposeWindow

	bsr write_result
	.word _ExitToShell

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
result_name:	.byte 15
	.ascii "PORTMAP1.result"
	.even
bounds:	.word 50, 50, 150, 200
rect:	.word 0, 0, 8, 8
title:	.byte 1
	.ascii "P"
	.even
