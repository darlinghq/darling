| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the port region fixture portrgn1. OpenPort and OpenCPort allocate the port's visRgn and clipRgn (Inside Macintosh: Imaging With QuickDraw,
| "OpenPort"): they are region handles like those of NewRgn, so the program may give them to the region routines, which resize them. For each port the
| program opens it, allocates a block of its own and fills it, makes the clipRgn a region of two rectangles with UnionRgn and sets visRgn with RectRgn; the
| record in "PORTRGN1.result" has the handles' sizes, the boxes and the number of bytes of the program's block that changed.
| It then changes the two regions of the port with RectRgn and draws: the pixels show whether the port draws by them.
	.include "portrgn1.inc"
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

	clr.l -(sp)
	.word _NewRgn
	move.l (sp)+,G_RGN_A(a5)
	move.l G_RGN_A(a5),-(sp)
	move.l #0x00000000,-(sp)		| left, top
	move.l #0x000A000A,-(sp)		| right, bottom
	.word _SetRectRgn
	clr.l -(sp)
	.word _NewRgn
	move.l (sp)+,G_RGN_B(a5)
	move.l G_RGN_B(a5),-(sp)
	move.l #0x00140014,-(sp)
	move.l #0x001E001E,-(sp)
	.word _SetRectRgn

	| Gives the region at offset \offset of the port the rectangle \rect, through the handle in the record
	.macro SET_REGION port, offset, rect
	move.l \port + \offset(a5),-(sp)
	pea \rect(pc)
	.word _RectRgn
	.endm

	.macro ON_RECT trap, rect
	pea \rect(pc)
	.word \trap
	.endm

	.macro PIXEL h, v, to
	clr.w -(sp)
	move.w #\h,-(sp)
	move.w #\v,-(sp)
	.word _GetPixel
	move.b (sp)+,d0
	sne G_RECORD + R_DRAW + \to(a5)
	.endm

	.macro DRAW_TEST port, to
	SET_REGION \port, 24, full_rect
	SET_REGION \port, 28, wide_rect
	ON_RECT _EraseRect, full_rect
	SET_REGION \port, 24, vis_rect
	ON_RECT _PaintRect, full_rect
	SET_REGION \port, 24, full_rect
	PIXEL 10, 10, \to
	PIXEL 2, 2, \to+1
	ON_RECT _EraseRect, full_rect
	SET_REGION \port, 28, small_rect
	ON_RECT _PaintRect, full_rect
	SET_REGION \port, 28, wide_rect
	PIXEL 20, 20, \to+2
	PIXEL 50, 50, \to+3
	.endm

	.macro PORT_TEST open, port, row, stage, draw
	move.w #\stage,G_RECORD + R_STAGE(a5)
	pea \port(a5)
	.word \open
	move.l \port + 24(a5),a0
	.word _GetHandleSize
	move.l d0,G_RECORD + \row + ROW_VIS_SIZE(a5)
	move.l \port + 28(a5),a0
	.word _GetHandleSize
	move.l d0,G_RECORD + \row + ROW_CLIP_SIZE(a5)
	move.l #GUARD_BYTES,d0
	.word _NewHandle
	move.l a0,G_GUARD(a5)
	move.l (a0),a0
	move.w #GUARD_BYTES - 1,d0
1:	move.b #0x5A,(a0)+
	dbra d0,1b
	| two rectangles that the region of a rectangle cannot hold: clipRgn grows
	move.l G_RGN_A(a5),-(sp)
	move.l G_RGN_B(a5),-(sp)
	move.l \port + 28(a5),-(sp)
	.word _UnionRgn
	move.l \port + 24(a5),-(sp)
	pea vis_rect(pc)
	.word _RectRgn
	move.l \port + 28(a5),a0
	.word _GetHandleSize
	move.l d0,G_RECORD + \row + ROW_CLIP_GROWN(a5)
	move.l \port + 28(a5),a0
	move.l (a0),a0
	move.l 2(a0),G_RECORD + \row + ROW_CLIP_BBOX(a5)
	move.l 6(a0),G_RECORD + \row + ROW_CLIP_BBOX + 4(a5)
	move.l \port + 24(a5),a0
	move.l (a0),a0
	move.l 2(a0),G_RECORD + \row + ROW_VIS_BBOX(a5)
	move.l 6(a0),G_RECORD + \row + ROW_VIS_BBOX + 4(a5)
	move.l G_GUARD(a5),a0
	move.l (a0),a0
	move.w #GUARD_BYTES - 1,d0
	moveq #0,d1
2:	cmp.b #0x5A,(a0)+
	beq 3f
	addq.l #1,d1
3:	dbra d0,2b
	move.l d1,G_RECORD + \row + ROW_GUARD_BAD(a5)
	DRAW_TEST \port, \draw
	.endm

	PORT_TEST _OpenPort, G_PORT, R_PORTS, 1, 0
	PORT_TEST _OpenCPort, G_CPORT, R_PORTS + ROW_SIZE, 2, 4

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
vis_rect:	.word 5, 6, 70, 80		| top, left, bottom, right
full_rect:	.word 0, 0, 100, 100
small_rect:	.word 0, 0, 40, 40
wide_rect:	.word -32767, -32767, 32767, 32767
result_name:	.byte 15
	.ascii "PORTRGN1.result"
