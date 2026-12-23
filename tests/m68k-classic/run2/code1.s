| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the run-loop fixture: main. Starts the Toolbox, opens a window and draws in it with QuickDraw, reads the pixels
| back from the window's pixel map, posts a mouse-down and a key-down event and takes them through WaitNextEvent, calls
| segment 2 through the jump table (_LoadSeg), writes the 32-byte result record to the file "RUN2.result" in the default
| directory and calls _ExitToShell.
	.include "run2.inc"
	.text
seg1_start:
	.word JT_FIRST_SEG1, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| the start-up sequence of Inside Macintosh: Macintosh Toolbox Essentials (InitGraf takes the address of thePort)
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs
	.word _InitCursor

	| 0(A5) is the address of thePort, and qd.randSeed starts as 1 (Imaging With QuickDraw, Table 2-1)
	move.l (a5),a0
	lea G_QD_THEPORT(a5),a1
	cmp.l a0,a1
	bne 2f
	bset #0,G_RECORD + R_FLAGS + 1(a5)
2:	cmp.l #1,G_QD_RANDSEED(a5)
	bne 3f
	bset #1,G_RECORD + R_FLAGS + 1(a5)
3:
	| NewCWindow(NIL, bounds, title, visible, documentProc, frontmost, no go-away, 0)
	clr.l -(sp)			| the result
	clr.l -(sp)			| wStorage
	pea win_bounds(pc)
	pea win_title(pc)
	move.w #0x0100,-(sp)		| visible = TRUE (a Boolean is the high byte of its word)
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)			| no go-away box
	clr.l -(sp)			| refCon
	.word _NewCWindow
	move.l (sp)+,G_WINDOW(a5)
	beq 4f
	bset #2,G_RECORD + R_FLAGS + 1(a5)
	move.l G_WINDOW(a5),-(sp)
	.word _SetPort

	| a black square at local (0,0)-(60,60) and a line of text
	pea fill_rect(pc)
	pea G_QD_BLACK(a5)
	.word _FillRect
	move.w #70,-(sp)
	move.w #90,-(sp)
	.word _MoveTo
	pea hello(pc)
	.word _DrawString

	| read the pixels back through the window's pixel map: portPixMap at 2(port), the handle's PixMap, baseAddr at 0,
	| rowBytes (the top two bits are flags) at 4, bounds at 6, pixelSize at 32 (Imaging With QuickDraw, PixMap)
	move.l G_WINDOW(a5),a0
	move.l 2(a0),a1
	move.l a1,d0
	beq 4f
	move.l (a1),a1
	move.l (a1),a2			| baseAddr
	move.l a2,d0
	beq 4f
	move.w 32(a1),G_RECORD + R_PIXSIZE(a5)
	bset #3,G_RECORD + R_FLAGS + 1(a5)
	moveq #5,d2			| local (5,5)
	lea G_RECORD + R_PIXEL_IN(a5),a3
	bsr read_pixel
	moveq #100,d2			| local (100,100)
	lea G_RECORD + R_PIXEL_OUT(a5),a3
	bsr read_pixel
4:
	| a mouse-down and a key-down through the Event Manager
	| _PostEvent: A0 = the event code, D0 = the message (Toolbox Essentials p. 2-130)
	move.w #1,a0			| mouseDown
	moveq #0,d0
	.word _PostEvent
	move.w #3,a0			| keyDown
	move.l #0x00004142,d0		| message: key code 0x41, character 'B'
	.word _PostEvent

	move.w #100,d6			| at most 100 passes
event_loop:
	subq.l #2,sp			| the result
	move.w #-1,-(sp)		| everyEvent
	pea G_EVENT(a5)
	move.l #1,-(sp)			| sleep
	clr.l -(sp)			| no mouse region
	.word _WaitNextEvent
	addq.l #2,sp			| the result
	addq.w #1,G_RECORD + R_WAITS(a5)
	move.w G_EVENT(a5),d0
	cmp.w #1,d0
	bne 5f
	addq.w #1,G_RECORD + R_MOUSE(a5)
5:	cmp.w #3,d0
	bne 6f
	move.l G_EVENT + 2(a5),G_RECORD + R_KEYMSG(a5)
6:	tst.w G_RECORD + R_MOUSE(a5)
	beq 7f
	tst.l G_RECORD + R_KEYMSG(a5)
	bne events_done
7:	dbra d6,event_loop
events_done:
	.if HOLD_PASSES
	move.w #HOLD_PASSES - 1,d6
hold_loop:
	subq.l #2,sp
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	dbra d6,hold_loop
	.endif

	| segment 2 through the jump table: _LoadSeg loads it
	jsr JT_SEG2_VALUE(a5)
	move.w d0,G_RECORD + R_SEG2(a5)
	move.w #1,G_RECORD + R_RETURNED(a5)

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

| the pixel at local (d2,d2) of the pixel map at (a1) whose pixels start at a2, stored at (a3) in the pixel size's width
read_pixel:
	move.w 6(a1),d3			| bounds.top
	move.w d2,d4
	sub.w d3,d4
	move.w 8(a1),d3			| bounds.left
	move.w d2,d5
	sub.w d3,d5
	move.w 4(a1),d3
	and.w #0x3FFF,d3		| rowBytes
	mulu.w d3,d4
	lea (a2,d4.l),a4
	cmp.w #1,32(a1)			| 1 bit: the pixel's bit, 0 or 1, in the low byte
	bne 0f
	move.w d5,d0
	lsr.w #3,d5			| the byte of the pixel
	move.b (a4,d5.w),d1
	and.w #7,d0
	not.w d0
	and.w #7,d0			| the bit number: bit 7 is the leftmost pixel
	btst d0,d1
	sne d1
	and.b #1,d1
	move.b d1,3(a3)
	rts
0:	cmp.w #32,32(a1)
	bne 1f
	lsl.l #2,d5
	move.l (a4,d5.l),(a3)
	rts
1:	cmp.w #16,32(a1)
	bne 2f
	add.l d5,d5
	move.w (a4,d5.l),d0
	move.w d0,2(a3)
	rts
2:	move.b (a4,d5.l),3(a3)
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
win_bounds:	.word 50, 50, 250, 250		| top, left, bottom, right
fill_rect:	.word 0, 0, 60, 60
win_title:	.byte 8
	.ascii "Run test"
hello:		.byte 5
	.ascii "Hello"
result_name:	.byte 11
	.ascii "RUN2.result"
