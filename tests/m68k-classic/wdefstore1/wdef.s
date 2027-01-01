| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'WDEF' 128 of the fixture wdefstore1: a window definition function (Inside Macintosh volume I, Window Manager, "Defining Your Own
| Windows"), FUNCTION MyWindow(varCode: INTEGER; theWindow: WindowPtr; message: INTEGER; param: LONGINT): LONGINT. Its frame is a band
| of TOP_BAND points above the content and SIDE_BAND at the other sides, all of it a drag region.
	.include "wdefstore1.inc"
	.text
	move.l (sp)+,a0			| the return address
	move.l (sp)+,d1			| param
	move.w (sp)+,d0			| message
	move.l (sp)+,a1			| theWindow
	addq.l #2,sp			| varCode
	clr.l (sp)			| the result
	movem.l d3/a2-a4,-(sp)		| the result is now at 16(sp)
	move.l a0,a2			| the return address
	move.l a1,a3			| the window
	move.w d0,d3			| the message
	cmp.w #wCalcRgns,d3
	bne 2f
	| the content region is the port rectangle in global coordinates, the structure the band around it
	lea -8(sp),sp
	move.w W_PORT_RECT(a3),d0
	sub.w W_BITS_TOP(a3),d0
	move.w d0,(sp)
	move.w W_PORT_RECT + 2(a3),d0
	sub.w W_BITS_LEFT(a3),d0
	move.w d0,2(sp)
	move.w W_PORT_RECT + 4(a3),d0
	sub.w W_BITS_TOP(a3),d0
	move.w d0,4(sp)
	move.w W_PORT_RECT + 6(a3),d0
	sub.w W_BITS_LEFT(a3),d0
	move.w d0,6(sp)
	move.l sp,a4
	move.l W_CONT_RGN(a3),-(sp)
	move.l a4,-(sp)
	.word _RectRgn
	sub.w #TOP_BAND,(a4)
	sub.w #SIDE_BAND,2(a4)
	add.w #SIDE_BAND,4(a4)
	add.w #SIDE_BAND,6(a4)
	move.l W_STRUC_RGN(a3),-(sp)
	move.l a4,-(sp)
	.word _RectRgn
	lea 8(sp),sp
	bra 9f
2:	cmp.w #wDraw,d3
	bne 3f
	move.l W_REF_CON(a3),a0
	addq.w #1,C_DRAWS(a0)
	move.l W_STRUC_RGN(a3),a0
	move.l (a0),a0
	pea RGN_BBOX(a0)
	.word _FrameRect
	bra 9f
3:	cmp.w #wDispose,d3
	bne 4f
	move.l W_REF_CON(a3),a0
	addq.w #1,C_DISPOSES(a0)
	bra 9f
4:	cmp.w #wHit,d3
	bne 9f
	| d1: the point, v in the high word
	move.l W_STRUC_RGN(a3),a0
	move.l (a0),a0
	bsr inside
	beq 9f
	move.l W_CONT_RGN(a3),a0
	move.l (a0),a0
	moveq #wInDrag,d2
	bsr inside
	beq 5f
	moveq #wInContent,d2
5:	move.l d2,16(sp)
9:	move.l a2,a0
	movem.l (sp)+,d3/a2-a4
	jmp (a0)

| whether the point d1 is in the box of the region at a0: d0 (and the Z flag) 0 for not
inside:
	moveq #0,d0
	cmp.w RGN_BBOX + 2(a0),d1
	blt 1f
	cmp.w RGN_BBOX + 6(a0),d1
	bge 1f
	swap d1
	cmp.w RGN_BBOX(a0),d1
	blt 2f
	cmp.w RGN_BBOX + 4(a0),d1
	bge 2f
	moveq #1,d0
2:	swap d1
1:	tst.w d0
	rts
