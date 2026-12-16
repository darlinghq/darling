| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'MDEF' 128 of the menu definition fixture mdef1: a menu definition procedure (Inside Macintosh volume I, Menu Manager, "Defining Your
| Own Menus"), PROCEDURE MyMenu(message: INTEGER; theMenu: MenuHandle; VAR menuRect: Rect; hitPt: Point; VAR whichItem: INTEGER), for a
| menu of three items of ITEM_HEIGHT pixels:
|   mSizeMsg    sets menuWidth and menuHeight to MENU_W and MENU_H;
|   mDrawMsg    paints the first item black, and records menuRect, whether thePort's portRect holds it (the port's coordinates are
|               global ones) and the pixels of the first and the second item that GetPixel reads back;
|   mChooseMsg  finds the item under hitPt (0 outside menuRect), inverts the old and the new item when they differ and sets whichItem.
| It counts the messages and writes what it saw in the application's record (mdef1.inc), through A5.
	.include "mdef1.inc"
	.text
	| a6: 8 whichItem, 12 hitPt, 16 menuRect, 20 theMenu, 24 message
	link a6,#-8			| -8(a6): an item's rectangle
	movem.l d3-d4/a3-a4,-(sp)
	move.l 16(a6),a3		| menuRect
	move.w 24(a6),d0
	cmp.w #MSG_SIZE,d0
	beq size
	cmp.w #MSG_DRAW,d0
	beq draw
	cmp.w #MSG_CHOOSE,d0
	beq choose
	bra out

size:
	addq.w #1,G_R + R_SIZES(a5)
	move.l 20(a6),a0
	move.l (a0),a0
	move.w #MENU_W,MI_WIDTH(a0)
	move.w #MENU_H,MI_HEIGHT(a0)
	bra out

draw:
	addq.w #1,G_R + R_DRAWS(a5)
	move.l (a3),G_R + R_DRAW_RECT(a5)
	move.l 4(a3),G_R + R_DRAW_RECT + 4(a5)
	move.l G_QD_THEPORT(a5),d0
	beq 1f
	move.l d0,a0
	move.w (a3),d0			| portRect (at 16) holds menuRect
	cmp.w 16(a0),d0
	blt 1f
	move.w 2(a3),d0
	cmp.w 18(a0),d0
	blt 1f
	move.w 4(a3),d0
	cmp.w 20(a0),d0
	bgt 1f
	move.w 6(a3),d0
	cmp.w 22(a0),d0
	bgt 1f
	move.w #1,G_R + R_PORT_OK(a5)
1:	moveq #1,d0
	bsr item_rect
	pea -8(a6)
	.word _PaintRect
	moveq #4,d0
	bsr pixel
	move.w d0,G_R + R_PIX1(a5)
	moveq #ITEM_HEIGHT + 4,d0
	bsr pixel
	move.w d0,G_R + R_PIX2(a5)
	bra out

choose:
	addq.w #1,G_R + R_CHOOSES(a5)
	moveq #0,d3			| the item under hitPt
	move.w 12(a6),d1		| hitPt.v
	move.w 14(a6),d2		| hitPt.h
	cmp.w (a3),d1
	blt 2f
	cmp.w 4(a3),d1
	bge 2f
	cmp.w 2(a3),d2
	blt 2f
	cmp.w 6(a3),d2
	bge 2f
	move.w d1,d3
	sub.w (a3),d3
	ext.l d3
	divu #ITEM_HEIGHT,d3
	addq.w #1,d3
2:	move.l 8(a6),a4			| whichItem
	move.w (a4),d4
	cmp.w d3,d4
	beq 4f
	tst.w d4
	beq 3f
	move.w d4,d0
	bsr item_rect
	pea -8(a6)
	.word _InvertRect
3:	tst.w d3
	beq 4f
	move.w d3,d0
	bsr item_rect
	pea -8(a6)
	.word _InvertRect
4:	move.w d3,(a4)
	cmp.w G_R + R_CHOOSE_MAX(a5),d3
	ble out
	move.w d3,G_R + R_CHOOSE_MAX(a5)

out:
	movem.l (sp)+,d3-d4/a3-a4
	unlk a6
	move.l (sp)+,a0
	lea 18(sp),sp
	jmp (a0)

| The rectangle of the item d0 (1 to 3) into -8(a6)
item_rect:
	subq.w #1,d0
	mulu #ITEM_HEIGHT,d0
	add.w (a3),d0
	move.w d0,-8(a6)
	add.w #ITEM_HEIGHT,d0
	move.w d0,-4(a6)
	move.w 2(a3),-6(a6)
	move.w 6(a3),-2(a6)
	rts

| GetPixel(left + 4, top + d0) of the menu: 1 for black, 0 for white, in d0
pixel:
	clr.w -(sp)
	move.w 2(a3),d1
	addq.w #4,d1
	move.w d1,-(sp)
	add.w (a3),d0
	move.w d0,-(sp)
	.word _GetPixel
	moveq #0,d0
	move.b (sp)+,d0
	beq 5f
	moveq #1,d0
5:	rts
