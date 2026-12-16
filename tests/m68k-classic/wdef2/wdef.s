| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'WDEF' 128 of the window definition drawing fixture wdef2: a window definition function (Inside Macintosh volume I, Window Manager,
| "Defining Your Own Windows"), FUNCTION MyWindow(varCode: INTEGER; theWindow: WindowPtr; message: INTEGER; param: LONGINT): LONGINT.
| The frame of its windows is a title bar, 20 rows high and black, over the content, and a one-pixel outline round the structure, which
| reaches 20 rows above, 3 columns left and right of and 3 rows below the content. Its messages:
|   wDraw (0)     paints the title bar and frames the structure in thePort, which the Window Manager makes the Window Manager port; notes
|                 the port; with a part code (a box to highlight) it only counts (byte 7 of ApplScratch)
|   wHit (1)      the part of the point in param (v in the high word): 0 outside the structure, 1 in the content, in the title bar 4 (a
|                 close box, 10 columns wide 5 in from the left edge), 6 (a zoom box 5 in from the right edge) or 2, 0 elsewhere
|   wCalcRgns (2) contRgn is the portRect in global coordinates, strucRgn that rectangle with the frame
|   wDrawGIcon (6) paints an 8 by 8 square in the bottom right corner of the portRect, in the window's port
| Every message is counted in the byte of its number in ApplScratch (wdef2.inc).
	.include "wdef2.inc"
	.set STRUC, 114			| WindowRecord.strucRgn
	.set CONT, 118			| WindowRecord.contRgn
	.text
	move.l (sp)+,a0			| the return address
	move.l (sp)+,d3			| param
	move.w (sp)+,d0			| message
	move.l (sp)+,a3			| theWindow
	move.w (sp)+,d2			| varCode
	clr.l (sp)			| the result
	movem.l d3-d4/a2-a4,-(sp)	| (the result is at 20(sp) from here)
	move.l a0,a4
	lea SCRATCH,a2
	cmp.w #6,d0
	bhi done
	addq.b #1,0(a2,d0.w)
	cmp.w #0,d0
	beq do_draw
	cmp.w #1,d0
	beq do_hit
	cmp.w #2,d0
	beq do_calc
	cmp.w #6,d0
	beq do_gicon
done:
	move.l a4,a0
	movem.l (sp)+,d3-d4/a2-a4
	jmp (a0)

| wCalcRgns
do_calc:
	lea -8(sp),sp
	move.l PORT_RECT(a3),(sp)
	move.l PORT_RECT + 4(a3),4(sp)
	pea (sp)
	.word _LocalToGlobal		| the top left
	pea 4(sp)
	.word _LocalToGlobal		| the bottom right
	move.l CONT(a3),-(sp)
	pea 4(sp)
	.word _RectRgn
	sub.w #20,(sp)
	sub.w #3,2(sp)
	add.w #3,4(sp)
	add.w #3,6(sp)
	move.l STRUC(a3),-(sp)
	pea 4(sp)
	.word _RectRgn
	lea 8(sp),sp
	bra done

| wDraw
do_draw:
	tst.l d3
	beq 1f
	addq.b #1,S_HILITE(a2)		| a box to highlight
	bra done
1:	pea S_PORT(a2)
	.word _GetPort
	lea -8(sp),sp
	move.l STRUC(a3),a0
	move.l (a0),a0
	move.l 2(a0),(sp)
	move.l 6(a0),4(sp)
	move.l CONT(a3),a0
	move.l (a0),a0
	move.w 2(a0),4(sp)		| the bottom is the content's top
	pea (sp)
	.word _PaintRect
	move.l STRUC(a3),a0
	move.l (a0),a0
	move.l 2(a0),(sp)
	move.l 6(a0),4(sp)
	pea (sp)
	.word _FrameRect
	lea 8(sp),sp
	bra done

| wHit
do_hit:
	move.l d3,d4
	swap d4				| v
	move.l STRUC(a3),a0
	move.l (a0),a0
	addq.l #2,a0
	move.l CONT(a3),a1
	move.l (a1),a1
	addq.l #2,a1
	moveq #0,d0
	cmp.w (a0),d4
	blt hit_done
	cmp.w 4(a0),d4
	bge hit_done
	cmp.w 2(a0),d3
	blt hit_done
	cmp.w 6(a0),d3
	bge hit_done
	cmp.w (a1),d4
	bge 2f
	| the title bar
	move.w 2(a0),d1
	add.w #5,d1
	cmp.w d1,d3
	blt hit_drag
	add.w #10,d1
	cmp.w d1,d3
	blt hit_close
	move.w 6(a0),d1
	sub.w #15,d1
	cmp.w d1,d3
	blt hit_drag
	add.w #10,d1
	cmp.w d1,d3
	blt hit_zoom
	bra hit_drag
2:	cmp.w 4(a1),d4			| the content, or the frame below it
	bge hit_done
	cmp.w 2(a1),d3
	blt hit_done
	cmp.w 6(a1),d3
	bge hit_done
	moveq #1,d0
	bra hit_done
hit_drag:
	moveq #2,d0
	bra hit_done
hit_close:
	moveq #4,d0
	bra hit_done
hit_zoom:
	moveq #6,d0
hit_done:
	move.l d0,20(sp)
	bra done

| wDrawGIcon
do_gicon:
	lea -8(sp),sp
	move.w PORT_RECT + 4(a3),d0
	move.w d0,4(sp)
	sub.w #8,d0
	move.w d0,(sp)
	move.w PORT_RECT + 6(a3),d0
	move.w d0,6(sp)
	sub.w #8,d0
	move.w d0,2(sp)
	pea (sp)
	.word _PaintRect
	lea 8(sp),sp
	bra done
