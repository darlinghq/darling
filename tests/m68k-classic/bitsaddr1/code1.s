| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the port BitMap fixture bitsaddr1: an offscreen image made the way programs did with a GrafPort. The program opens a port with OpenPort,
| gives it with SetPortBits a BitMap whose row size and bounds are set but whose base address is not yet, stores the address of its memory in the
| port's portBits.baseAddr and draws. The port's record must show the BitMap after SetPortBits (the program copies portBits from there to draw into the
| image itself), and the drawing belongs in the memory (Inside Macintosh: Imaging With QuickDraw, "The GrafPort Record" and "SetPortBits"). The screen's
| BitMap then gives the port the screen again. What it finds goes to the file "BITSADDR1.result".
	.include "bitsaddr1.inc"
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

	move.w #1,G_RECORD + R_STAGE(a5)
	pea G_PORT(a5)
	.word _OpenPort
	move.l G_PORT + 2(a5),a3		| a3: the screen's memory
	moveq #0,d3
	move.w G_PORT + 6(a5),d3
	mulu.w #35,d3
	lea 15(a3,d3.l),a3		| a3: a byte of row 35 of the screen
	move.b #SCREEN_MARK,(a3)
	move.b (a3),G_RECORD + R_SCR_BEFORE(a5)

	clr.l G_BITS(a5)
	move.w #OFF_ROWBYTES,G_BITS + 4(a5)
	clr.l G_BITS + 6(a5)		| bounds: top, left
	move.l #(100 << 16) + 480,G_BITS + 10(a5)
	pea G_BITS(a5)
	.word _SetPortBits
	move.w G_PORT + 6(a5),G_RECORD + R_ROWBYTES(a5)
	move.l G_PORT + 8(a5),G_RECORD + R_BOUNDS(a5)
	move.l G_PORT + 12(a5),G_RECORD + R_BOUNDS + 4(a5)

	move.l #OFF_BYTES,d0
	.word _NewPtrClear
	move.l a0,d4			| d4: the image
	move.l d4,G_PORT + 2(a5)
	pea rect_a(pc)
	.word _PaintRect
	move.w #2,G_RECORD + R_STAGE(a5)
	move.l d4,a0
	move.b 35 * OFF_ROWBYTES + 2(a0),G_RECORD + R_IN(a5)
	move.b 5 * OFF_ROWBYTES + 2(a0),G_RECORD + R_OUT(a5)
	move.b (a3),G_RECORD + R_SCR_AFTER(a5)

	move.w G_SB_ROWBYTES(a5),G_RECORD + R_SB_ROWBYTES(a5)
	pea G_SB_BASE(a5)
	.word _SetPortBits
	move.w G_PORT + 6(a5),G_RECORD + R_BACK_ROWBYTES(a5)

	pea G_PORT(a5)
	.word _ClosePort
	move.w #3,G_RECORD + R_STAGE(a5)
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
rect_a:		.word 30, 0, 40, 100		| top, left, bottom, right
result_name:	.byte 16
	.ascii "BITSADDR1.result"
