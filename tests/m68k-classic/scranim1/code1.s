| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the palette animation fixture scranim1, a program of 256 colors that animates the screen's colors and writes pixels itself.
| It makes a window with a palette of 256 animated entries (NewPalette, SetPalette, ActivatePalette), and makes the color table that
| AnimatePalette takes its colors from with Palette2CTab, which resizes the table to the palette's 256 entries (Inside Macintosh: Advanced
| Color Imaging Reference, "Palette2CTab"): once for a cleared handle of the right size whose ctSize is 0, once for an 8-byte handle.
| It then writes three blocks of 60 x 40 pixels of the animated entry: A straight into the main device's memory (gdPMap's baseAddr) on the
| desk, B there inside the window's content, and C through the window's pixel map at a place outside the window (on a Mac a window's
| pixel map is the screen's: Imaging With QuickDraw, "The PixMap Record"). AnimatePalette sets the entry to red, the host photographs the
| screen (SCRANIM1.p1, then the program waits for SCRANIM1.g1), then to green (p2, g2): the blocks show the entry's color each time.
| The results go to the file "SCRANIM1.result".
	.include "scranim1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro MARK name
	bsr clear_pb
	lea \name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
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
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,G_GD(a5)
	move.l G_GD(a5),a0
	move.l (a0),a1
	move.l GD_PMAP(a1),a2
	move.l (a2),a2
	move.w PM_PIXELSIZE(a2),G_RECORD + R_DEPTH(a5)
	move.l PM_BASEADDR(a2),G_BASE(a5)
	move.w PM_ROWBYTES(a2),d0
	and.w #0x3FFF,d0
	move.w d0,G_ROWBYTES(a5)

	| the window, a plainDBox in front of all the others
	move.w #2,G_RECORD + R_STAGE(a5)
	move.w #WIN_TOP,G_RECT(a5)
	move.w #WIN_LEFT,G_RECT + 2(a5)
	move.w #WIN_TOP + 100,G_RECT + 4(a5)
	move.w #WIN_LEFT + 100,G_RECT + 6(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	move.w #2,-(sp)				| plainDBox
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,G_WIN(a5)
	move.l G_WIN(a5),a0
	move.l CPORT_PMAP(a0),a0
	move.l (a0),a0
	move.l PM_BOUNDS(a0),G_RECORD + R_PM_BOUNDS(a5)
	move.l PM_BOUNDS + 4(a0),G_RECORD + R_PM_BOUNDS + 4(a5)

	| the palette: 256 entries, animated and explicit (the colors black), the window's, activated
	move.w #3,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	move.w #256,-(sp)
	clr.l -(sp)
	move.w #0x000C,-(sp)			| pmAnimated + pmExplicit
	clr.w -(sp)
	.word _NewPalette
	move.l (sp)+,G_PAL(a5)
	move.l G_WIN(a5),-(sp)
	move.l G_PAL(a5),-(sp)
	move.w #0x0100,-(sp)			| cUpdates = TRUE
	.word _SetPalette
	move.l G_WIN(a5),-(sp)
	.word _ActivatePalette

	| the color tables: a cleared handle of a whole table whose ctSize says 1 entry, and an 8-byte one; Palette2CTab makes both 256 entries
	move.w #4,G_RECORD + R_STAGE(a5)
	move.l #8 + 256 * 8,d0
	.word _NewHandleClear
	move.l a0,G_CTAB(a5)
	move.l G_PAL(a5),-(sp)
	move.l G_CTAB(a5),-(sp)
	.word _Palette2CTab
	move.l G_CTAB(a5),a0
	move.l (a0),a0
	move.w CT_SIZE(a0),G_RECORD + R_CT_SIZE(a5)
	moveq #8,d0
	.word _NewHandleClear
	move.l a0,G_SMALL(a5)
	move.l G_PAL(a5),-(sp)
	move.l G_SMALL(a5),-(sp)
	.word _Palette2CTab
	move.l G_SMALL(a5),a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SMALL_SIZE(a5)
	move.l G_SMALL(a5),a0
	move.l (a0),a0
	move.w CT_SIZE(a0),G_RECORD + R_SMALL_CTSIZE(a5)
	bsr spin

	| the blocks: A and B into the screen's memory, C through the window's pixel map
	move.w #5,G_RECORD + R_STAGE(a5)
	move.l G_BASE(a5),a0
	move.w G_ROWBYTES(a5),d1
	move.w #A_Y,d0
	mulu.w d1,d0
	adda.l d0,a0
	adda.w #A_X,a0
	bsr fill
	move.l G_BASE(a5),a0
	move.w G_ROWBYTES(a5),d1
	move.w #B_Y,d0
	mulu.w d1,d0
	adda.l d0,a0
	adda.w #B_X,a0
	bsr fill
	move.l G_WIN(a5),a0
	move.l CPORT_PMAP(a0),a0
	move.l (a0),a2
	move.l PM_BASEADDR(a2),a0
	move.w PM_ROWBYTES(a2),d1
	and.w #0x3FFF,d1
	move.w #C_Y - WIN_TOP,d0		| the local v of the block
	sub.w PM_BOUNDS(a2),d0			| - bounds.top
	muls.w d1,d0
	adda.l d0,a0
	move.w #C_X - WIN_LEFT,d0		| the local h
	sub.w PM_BOUNDS + 2(a2),d0		| - bounds.left
	ext.l d0
	adda.l d0,a0
	bsr fill

	| the entry red, then green
	move.w #6,G_RECORD + R_STAGE(a5)
	move.l #0xFFFF0000,d0
	moveq #0,d1
	bsr animate
	lea G_RECORD + R_E1(a5),a1
	bsr read_entry
	bsr spin
	MARK name_p1
	lea name_g1(pc),a0
	bsr await_file
	move.w #7,G_RECORD + R_STAGE(a5)
	move.l #0x0000FFFF,d0
	moveq #0,d1
	bsr animate
	lea G_RECORD + R_E2(a5),a1
	bsr read_entry
	bsr spin
	MARK name_p2
	lea name_g2(pc),a0
	bsr await_file

	move.w #8,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| fill: a block of 60 x 40 pixels of ENTRY at a0, rows of G_ROWBYTES or d1 bytes (d1 is the row size)
fill:
	moveq #39,d3
1:	move.l a0,a1
	moveq #59,d4
2:	move.b #ENTRY,(a1)+
	dbra d4,2b
	moveq #0,d2
	move.w d1,d2
	adda.l d2,a0
	dbra d3,1b
	rts

| animate: entry ENTRY of G_CTAB gets red and green from d0 (high and low word) and blue from d1, then AnimatePalette(window, G_CTAB, ENTRY,
| ENTRY, 1)
animate:
	move.l G_CTAB(a5),a0
	move.l (a0),a0
	lea CT_TABLE + 8 * ENTRY(a0),a0
	move.l d0,2(a0)
	move.w d1,6(a0)
	move.l G_WIN(a5),-(sp)
	move.l G_CTAB(a5),-(sp)
	move.w #ENTRY,-(sp)
	move.w #ENTRY,-(sp)
	move.w #1,-(sp)
	.word _AnimatePalette
	rts

| read_entry: the color of entry ENTRY of the main device's table to (a1)
read_entry:
	move.l G_GD(a5),a0
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	move.l PM_TABLE(a0),a0
	move.l (a0),a0
	lea CT_TABLE + 8 * ENTRY(a0),a0
	move.l 2(a0),(a1)
	move.w 6(a0),4(a1)
	rts

| spin: the event loop for 30 passes, so that the screen is shown
spin:
	moveq #29,d2
1:	move.l d2,-(sp)
	clr.w -(sp)
	clr.w -(sp)
	pea G_EVENT(a5)
	move.l #1,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	move.l (sp)+,d2
	dbra d2,1b
	rts

| await_file: waits, in WaitNextEvent, until the file named by (a0) exists in the default directory (the host's script makes it after its
| screenshot)
await_file:
	move.l a0,a4
	move.l #3000000,d2
1:	bsr clear_pb
	move.l a4,G_PB + IO_NAMEPTR(a5)
	move.b #1,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 2f
	lea G_PB(a5),a0
	.word _Close
	rts
2:	move.l d2,-(sp)
	clr.w -(sp)
	clr.w -(sp)
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	move.l (sp)+,d2
	subq.l #1,d2
	bne 1b
	rts

write_result:
	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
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

	.even
result_name:	.byte 15
	.ascii "SCRANIM1.result"
title:		.byte 1
	.ascii "a"
name_p1:	.byte 11
	.ascii "SCRANIM1.p1"
name_p2:	.byte 11
	.ascii "SCRANIM1.p2"
name_g1:	.byte 11
	.ascii "SCRANIM1.g1"
name_g2:	.byte 11
	.ascii "SCRANIM1.g2"
