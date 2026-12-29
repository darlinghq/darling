| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the port pixel map fixture portpix1: an offscreen image made the way programs did before offscreen worlds. The program opens a CGrafPort with
| OpenCPort, points the port's pixel map (baseAddr, rowBytes, bounds) at memory of its own and draws; the drawing belongs in that memory and not on the
| screen (Inside Macintosh: Imaging With QuickDraw, "OpenCPort" and "The Color Graphics Port": the port draws into the pixel map that portPixMap leads to).
| It then stores a handle to a pixel map of its own in portPixMap and draws again. Last it gives the port a third pixel map with SetPortPix, draws, and copies
| from the port with CopyBits by its portBits, which leads to that map ("SetPortPix"). What it finds goes to the file "PORTPIX1.result".
	.include "portpix1.inc"
	.text
seg1_start:
	.word 0, 1

| the address of the byte at row, column of the 8-bit image at \base
	.macro AT base, row, col, reg
	move.l \base,\reg
	add.l #\row * OFF_ROWBYTES + \col,\reg
	.endm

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

	move.w #1,G_RECORD + R_STAGE(a5)
	pea G_CPORT(a5)
	.word _OpenCPort
	move.l G_CPORT + 2(a5),a2	| a2: the handle of the port's pixel map
	move.l (a2),a1
	move.w 32(a1),G_RECORD + R_DEPTH(a5)
	move.l (a1),a3			| a3: the screen's memory
	moveq #0,d3
	move.w 4(a1),d3
	and.w #0x3FFF,d3
	mulu.w #35,d3
	lea 15(a3,d3.l),a3		| a3: the screen at row 35, column 15
	move.b #SCREEN_MARK,(a3)		| a byte of our own in the screen, which drawing offscreen leaves
	move.b (a3),G_RECORD + R_SCR_BEFORE(a5)

	move.l #OFF_BYTES,d0
	.word _NewPtrClear
	move.l a0,d4			| d4: the first image
	move.l (a2),a1
	move.l d4,(a1)
	move.w #0x8000 + OFF_ROWBYTES,4(a1)
	clr.l 6(a1)			| bounds: top, left
	move.l #(50 << 16) + OFF_ROWBYTES,10(a1)
	pea rect_a(pc)
	.word _PaintRect
	move.w #2,G_RECORD + R_STAGE(a5)
	AT d4, 35, 15, a0
	move.b (a0),G_RECORD + R_A_IN(a5)
	AT d4, 5, 15, a0
	move.b (a0),G_RECORD + R_A_OUT(a5)
	move.b (a3),G_RECORD + R_SCR_AFTER(a5)

	| a pixel map of the program's own in the portPixMap field
	move.l #OFF_BYTES,d0
	.word _NewPtrClear
	move.l a0,d5			| d5: the second image
	moveq #PIXMAP_BYTES,d0
	.word _NewHandle
	move.l a0,d6
	move.l (a2),a1
	move.l (a0),a0
	moveq #PIXMAP_BYTES / 2 - 1,d0
2:	move.w (a1)+,(a0)+
	dbra d0,2b
	move.l d6,a0
	move.l (a0),a0
	move.l d5,(a0)
	move.l d6,G_CPORT + 2(a5)
	pea rect_b(pc)
	.word _PaintRect
	move.w #3,G_RECORD + R_STAGE(a5)
	AT d5, 15, 65, a0
	move.b (a0),G_RECORD + R_B_IN(a5)
	AT d5, 35, 15, a0
	move.b (a0),G_RECORD + R_B_OUT(a5)
	AT d4, 15, 65, a0
	move.b (a0),G_RECORD + R_A_STILL(a5)

	| a third pixel map, given to the port by SetPortPix
	move.l #OFF_BYTES,d0
	.word _NewPtrClear
	move.l a0,d4			| d4: the third image
	moveq #PIXMAP_BYTES,d0
	.word _NewHandle
	move.l a0,d7
	move.l d6,a1
	move.l (a1),a1
	move.l (a0),a0
	moveq #PIXMAP_BYTES / 2 - 1,d0
3:	move.w (a1)+,(a0)+
	dbra d0,3b
	move.l d7,a0
	move.l (a0),a0
	move.l d4,(a0)
	move.l d7,-(sp)
	.word _SetPortPix
	cmp.l G_CPORT + 2(a5),d7
	bne 4f
	move.l #1,G_RECORD + R_FIELD(a5)
4:	pea rect_c(pc)
	.word _PaintRect
	AT d4, 45, 5, a0
	move.b (a0),G_RECORD + R_C_IN(a5)
	AT d4, 15, 65, a0
	move.b (a0),G_RECORD + R_C_OUT(a5)
	pea G_CPORT + 2(a5)		| CopyBits(&port.portBits, the second map, rect_c, rect_c, srcCopy, NIL)
	move.l d6,a0
	move.l (a0),-(sp)
	pea rect_c(pc)
	pea rect_c(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	AT d5, 45, 5, a0
	move.b (a0),G_RECORD + R_COPY_IN(a5)
	move.b (a3),G_RECORD + R_SCR_END(a5)

	pea G_CPORT(a5)
	.word _CloseCPort
	move.w #4,G_RECORD + R_STAGE(a5)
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
rect_a:		.word 30, 10, 40, 30		| top, left, bottom, right
rect_b:		.word 10, 60, 20, 80
rect_c:		.word 40, 0, 50, 10
result_name:	.byte 15
	.ascii "PORTPIX1.result"
