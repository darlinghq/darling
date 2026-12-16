| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the window definition drawing fixture wdef2, an application (Inside Macintosh volume I and Macintosh Toolbox Essentials,
| Window Manager, "Defining Your Own Windows"). The application's 'WDEF' 128 (wdef.s) draws the frame of its windows on the classic screen.
| It makes two windows with it, A and B in front of it overlapping its lower right, lets the event loop run so that the Window Manager
| paints the screen, draws B's size box (DrawGrowIcon, wDrawGIcon) and records: screenBits, the windows, the definition's counters, the bounds
| of A's strucRgn and contRgn (what wCalcRgns made), FindWindow at seven global points, whether the Window Manager port's pixels are
| the screen's and the definition drew in it. The record and the screen's pixels go to WDEF2.r1. Then, for at most HOLD_PASSES passes
| of 6 ticks, the first mouse-down: FindWindow, and TrackGoAway when it is in A's close box; the part and TrackGoAway's result and the count of
| the definition's highlight draws go to WDEF2.r2.
	.include "wdef2.inc"
	.text
seg1_start:
	.word 0, 1

	| NewWindow(NIL, \rect, title, TRUE, 128 * 16, -1, TRUE, 0) into the long at \out(a5)
	.macro MAKE rect, title, out
	clr.l -(sp)
	clr.l -(sp)
	pea \rect(pc)
	pea \title(pc)
	move.w #0x0100,-(sp)
	move.w #128 * 16,-(sp)
	move.l #-1,-(sp)
	move.w #0x0100,-(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,\out(a5)
	.endm

main:
	lea -BELOW_A5(a5),a0
	move.w #BELOW_A5 / 4 - 2,d0
1:	clr.l (a0)+
	dbra d0,1b
	lea SCRATCH,a0
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+
	move.l #RECORD_MAGIC,G_R1 + R1_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_R1 + R1_STAGE(a5)
	MAKE rect_a, title_a, G_R1 + R1_WINDOWS
	MAKE rect_b, title_b, G_R1 + R1_WINDOWS + 4

	move.w #2,G_R1 + R1_STAGE(a5)
	move.w #SETTLE_PASSES,d6
	bsr pump
	move.l G_R1 + R1_WINDOWS + 4(a5),-(sp)
	.word _SetPort
	move.l G_R1 + R1_WINDOWS + 4(a5),-(sp)
	.word _DrawGrowIcon
	move.w #10,d6
	bsr pump

	| the record (A's port is the screen's memory: its pixel map's bounds are minus A's global origin)
	move.w #3,G_R1 + R1_STAGE(a5)
	lea G_QD_SCREENBITS(a5),a0
	lea G_R1 + R1_SB(a5),a1
	moveq #13,d0
1:	move.b (a0)+,(a1)+
	dbra d0,1b
	move.l G_R1 + R1_WINDOWS(a5),a0
	lea G_R1 + R1_PMB(a5),a2
	tst.w 6(a0)			| a GrafPort (rowBytes without the flag bit of portVersion): portBits.bounds, else the pixel map's
	bmi 4f
	move.l 8(a0),(a2)+
	move.l 12(a0),(a2)+
	bra 5f
4:	move.l 2(a0),a1			| portPixMap
	move.l (a1),a1
	move.l 6(a1),(a2)+
	move.l 10(a1),(a2)+
5:
	move.l 114(a0),a1		| strucRgn
	move.l (a1),a1
	lea G_R1 + R1_STRUC(a5),a2
	move.l 2(a1),(a2)+
	move.l 6(a1),(a2)+
	move.l 118(a0),a1		| contRgn
	move.l (a1),a1
	move.l 2(a1),(a2)+
	move.l 6(a1),(a2)+

	lea points(pc),a2
	lea G_R1 + R1_FIND(a5),a3
	moveq #FIND_COUNT - 1,d7
find_loop:
	clr.w -(sp)
	move.l (a2)+,-(sp)
	pea 2(a3)
	.word _FindWindow
	move.w (sp)+,(a3)
	addq.l #6,a3
	dbra d7,find_loop

	lea SCRATCH,a0
	lea G_R1 + R1_SCRATCH(a5),a1
	move.l (a0)+,(a1)+
	move.l (a0)+,(a1)+
	move.l (a0)+,(a1)+

	| the Window Manager port: its pixels are the screen's, and the definition drew in it
	pea G_PORT(a5)
	.word _GetWMgrPort
	move.l G_PORT(a5),a0
	tst.w 6(a0)			| a GrafPort: portBits.baseAddr, else the pixel map's
	bpl 6f
	move.l 2(a0),a1			| portPixMap
	move.l (a1),a1
	move.l (a1),d0			| baseAddr
	bra 7f
6:	move.l 2(a0),d0
7:	cmp.l G_QD_SCREENBITS(a5),d0
	bne 1f
	addq.w #1,G_R1 + R1_WMGR(a5)
1:	move.l SCRATCH + S_PORT,d0
	cmp.l G_PORT(a5),d0
	bne 2f
	addq.w #2,G_R1 + R1_WMGR(a5)
2:	move.w #4,G_R1 + R1_STAGE(a5)
	lea name_r1(pc),a1
	lea G_R1(a5),a2
	move.l #R1_SIZE,d3
	moveq #1,d4
	bsr write_file

	| the mouse: the first mouse-down
	move.w #HOLD_PASSES,d6
	beq done
mouse_loop:
	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #6,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	tst.w d0
	beq 9f
	move.w G_EVENT(a5),d0
	cmp.w #UPDATE_EVT,d0
	bne 1f
	bsr update_one
	bra 9f
1:	cmp.w #MOUSE_DOWN,d0
	bne 9f
	addq.w #1,G_R1 + R1_DOWNS(a5)
	clr.w -(sp)
	move.l G_EVENT + 10(a5),-(sp)
	pea G_WIN(a5)
	.word _FindWindow
	move.w (sp)+,G_R1 + R1_PART(a5)
	cmp.w #IN_GO_AWAY,G_R1 + R1_PART(a5)
	bne done
	clr.w -(sp)
	move.l G_WIN(a5),-(sp)
	move.l G_EVENT + 10(a5),-(sp)
	.word _TrackGoAway
	move.w (sp)+,G_R1 + R1_GOAWAY(a5)
	bra done
9:	subq.w #1,d6
	bne mouse_loop
done:
	move.w #5,G_R1 + R1_STAGE(a5)
	lea SCRATCH,a0
	moveq #0,d0
	move.b S_HILITE(a0),d0
	move.w d0,G_R1 + R1_HILITE(a5)
	lea name_r2(pc),a1
	lea G_R1 + R1_DOWNS(a5),a2
	move.l #8,d3
	moveq #0,d4
	bsr write_file
	.word _ExitToShell

| d6 passes of the event loop of 1 tick; an update event is answered with BeginUpdate and EndUpdate
pump:
1:	clr.w -(sp)
	move.w #-1,-(sp)
	pea G_EVENT(a5)
	moveq #1,d0
	move.l d0,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	move.w (sp)+,d0
	tst.w d0
	beq 3f
	cmp.w #UPDATE_EVT,G_EVENT(a5)
	bne 3f
	bsr update_one
3:	subq.w #1,d6
	bne 1b
	rts

update_one:
	move.l G_EVENT + 2(a5),-(sp)
	.word _BeginUpdate
	move.l G_EVENT + 2(a5),-(sp)
	.word _EndUpdate
	rts

| Writes d3 bytes from a2, and with d4 non-zero the screen's pixels after them, to the file named by a1
write_file:
	move.l a1,-(sp)
	bsr clear_pb
	move.l (sp),G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	move.l (sp)+,a1
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	move.l a2,G_PB + IO_BUFFER(a5)
	move.l d3,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	tst.w d4
	beq 15f
	| the pixels: rowBytes (without its flag bits) times the height, from baseAddr
	move.l G_QD_SCREENBITS(a5),G_PB + IO_BUFFER(a5)
	moveq #0,d0
	move.w G_QD_SCREENBITS + 4(a5),d0
	and.w #0x3FFF,d0
	move.w G_QD_SCREENBITS + 10(a5),d1
	sub.w G_QD_SCREENBITS + 6(a5),d1
	mulu d1,d0
	move.l d0,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l d3,G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
15:	lea G_PB(a5),a0
	.word _Close
20:	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

	.even
| the content rectangles (top, left, bottom, right, global)
rect_a:		.word 70, 60, 150, 260
rect_b:		.word 120, 200, 220, 420
| the FindWindow points (v, h): A's title bar, close box and zoom box; A's content; the desk; B's content; the frame below A's content
points:		.word 60, 120
		.word 60, 66
		.word 60, 252
		.word 100, 100
		.word 300, 40
		.word 180, 300
		.word 151, 100
title_a:	.byte 1
	.ascii "A"
title_b:	.byte 1
	.ascii "B"
	.even
name_r1:	.byte 8
	.ascii "WDEF2.r1"
	.even
name_r2:	.byte 8
	.ascii "WDEF2.r2"
