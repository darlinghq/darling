| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the rgncl1 fixture: main. Exercises a region resource and a region defined by framing a rounded rectangle.
| Writes the 32-byte result record to the file "RGNCL1.result" in the default
| directory, then _ExitToShell.
	.include "rgncl1.inc"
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
	| Defining a region works after Toolbox initialization, before an application window has been made.
	clr.l -(sp)
	.word _NewRgn
	move.l (sp)+,G_DEFINED_RGN(a5)
	move.l G_DEFINED_RGN(a5),G_RECORD + R_DEFINED_RGN(a5)
	.word _OpenRgn
	pea rounded_rect(pc)
	move.w #8,-(sp)
	move.w #8,-(sp)
	.word _FrameRoundRect
	move.l G_DEFINED_RGN(a5),-(sp)
	.word _CloseRgn
	clr.w -(sp)
	move.l #(18 << 16) + 25,-(sp)
	move.l G_DEFINED_RGN(a5),-(sp)
	.word _PtInRgn
	move.w (sp)+,d0
	lsr.w #8,d0
	move.w d0,G_RECORD + R_DEFINED_IN(a5)
	clr.w -(sp)
	clr.l -(sp)
	move.l G_DEFINED_RGN(a5),-(sp)
	.word _PtInRgn
	move.w (sp)+,d0
	lsr.w #8,d0
	move.w d0,G_RECORD + R_DEFINED_CORNER(a5)
	move.l G_DEFINED_RGN(a5),a0
	move.l (a0),a0
	move.w 8(a0),G_RECORD + R_DEFINED_RIGHT(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea win_rect(pc)
	pea win_title(pc)
	move.b #1,-(sp)			| visible
	clr.w -(sp)			| procID
	move.l #-1,-(sp)		| in front of all windows
	clr.b -(sp)			| no go-away box
	clr.l -(sp)
	.word _NewWindow
	move.l (sp),G_WINDOW(a5)
	.word _SetPort			| (the window is on the stack)
	pea local_rect(pc)
	.word _EraseRect
	| a region resource ('Rgn ' 128): classic region data of an octagon, in a handle that the Resource Manager made
	clr.l -(sp)
	move.l #0x52676E20,-(sp)	| 'Rgn '
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,G_RGN(a5)
	move.l G_RGN(a5),G_RECORD + R_RGN(a5)
	| inside and outside points (v in the high word)
	move.l #(20 << 16) + 20,d3
	bsr ptinrgn
	move.w d0,G_RECORD + R_IN(a5)
	move.l #(11 << 16) + 11,d3
	bsr ptinrgn
	move.w d0,G_RECORD + R_OUT(a5)
	| clip to the region and paint the whole window: black only inside
	pea local_rect(pc)
	.word _EraseRect
	move.l G_RGN(a5),-(sp)
	.word _SetClip
	pea local_rect(pc)
	.word _PaintRect
	clr.w -(sp)
	move.w #20,-(sp)		| h
	move.w #20,-(sp)		| v
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0
	move.w d0,G_RECORD + R_CLIP_IN(a5)
	clr.w -(sp)
	move.w #11,-(sp)
	move.w #11,-(sp)
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0
	move.w d0,G_RECORD + R_CLIP_OUT(a5)
	| move the region by 100 right and 50 down
	move.l G_RGN(a5),-(sp)
	move.w #100,-(sp)
	move.w #50,-(sp)
	.word _OffsetRgn
	move.l #(70 << 16) + 120,d3
	bsr ptinrgn
	move.w d0,G_RECORD + R_IN_MOVED(a5)
	move.l #(20 << 16) + 20,d3
	bsr ptinrgn
	move.w d0,G_RECORD + R_OUT_MOVED(a5)
	move.l G_RGN(a5),a0
	move.l (a0),a0
	move.w 4(a0),G_RECORD + R_LEFT(a5)	| rgnBBox.left

	| the result file
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
finish:
	.word _ExitToShell

| PtInRgn of the point in d3 and the region G_RGN: the Boolean in the high byte of d0 shifted down to a word 0 or 1
ptinrgn:
	clr.w -(sp)
	move.l d3,-(sp)
	move.l G_RGN(a5),-(sp)
	.word _PtInRgn
	move.w (sp)+,d0
	lsr.w #8,d0
	rts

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

win_rect:	.word 60, 60, 160, 160
local_rect:	.word 0, 0, 100, 100
rounded_rect:	.word 0, 0, 38, 53
win_title:	.byte 1
	.ascii "W"
	.even
result_name:	.byte 13
	.ascii "RGNCL1.result"
