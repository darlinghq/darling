| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the screen depth fixture depth24, an application of the time of 4 colors and 16 colors that has the screen to itself (a SIZE resource
| without acceptSuspendResumeEvents). It asks the main device which depths it has (HasDepth, selector 0x0A14 of PaletteDispatch), sets the
| screen to 4 bits (SetDepth, selector 0x0A13), reads the device's pixel map and color table, writes color indexes straight into the memory of the pixel
| map and paints a rectangle in a window with QuickDraw; it recolors an entry of the hardware table through the video driver; then the same for 2 bits;
| then back to 8 bits. Between phases it waits (in the event loop) for the host's screenshot (a file DEPTH24.gN that the host makes after the program
| made DEPTH24.pN). The results of the calls and the device's pixel maps go to the file "DEPTH24.result", checked by check_result.py; the screenshots by
| check_shots.py.
	.include "depth24.inc"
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

| HASDEPTH depth, which, flags: the result word is left on the stack
	.macro HASDEPTH depth, which, flags
	subq.w #2,sp
	move.l G_GD(a5),-(sp)
	move.w #\depth,-(sp)
	move.w #\which,-(sp)
	move.w #\flags,-(sp)
	move.l #SEL_HASDEPTH,d0
	.word _PaletteDispatch
	.endm

	.macro SETDEPTH depth, which, flags
	subq.w #2,sp
	move.l G_GD(a5),-(sp)
	move.w #\depth,-(sp)
	move.w #\which,-(sp)
	move.w #\flags,-(sp)
	move.l #SEL_SETDEPTH,d0
	.word _PaletteDispatch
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
	move.w GD_REFNUM(a1),G_REF(a5)

	| which depths the screen has
	HASDEPTH 4,0,0
	move.w (sp)+,G_RECORD + R_HAS4(a5)
	HASDEPTH 2,0,0
	move.w (sp)+,G_RECORD + R_HAS2(a5)
	HASDEPTH 5,0,0
	move.w (sp)+,G_RECORD + R_HAS5(a5)

	| 4 bits, as a game asks for it (the color flag and the "all depths" flag)
	move.w #2,G_RECORD + R_STAGE(a5)
	SETDEPTH 4,1,1
	move.w (sp)+,G_RECORD + R_SET4(a5)
	HASDEPTH 4,1,1
	move.w (sp)+,G_RECORD + R_HAS4B(a5)
	bsr read_map
	move.w d0,G_RECORD + R_D4_DEPTH(a5)
	move.w d1,G_RECORD + R_D4_ROWBYTES(a5)
	move.l PM_BASEADDR(a2),G_RECORD + R_BASE4(a5)
	move.l PM_BOUNDS(a2),G_RECORD + R_D4_BOUNDS(a5)
	move.l PM_BOUNDS + 4(a2),G_RECORD + R_D4_BOUNDS + 4(a5)
	move.w PM_TYPE(a2),G_RECORD + R_D4_TYPE(a5)
	move.w PM_CMPSIZE(a2),G_RECORD + R_D4_CMP(a5)
	move.l G_GD(a5),a0
	move.l (a0),a1
	move.l GD_RECT(a1),G_RECORD + R_D4_GDRECT(a5)
	move.l GD_RECT + 4(a1),G_RECORD + R_D4_GDRECT + 4(a5)
	bsr read_table				| a3 = the color table
	move.w 6(a3),G_RECORD + R_D4_CTSIZE(a5)
	move.w 4(a3),G_RECORD + R_D4_CTFLAGS(a5)
	move.l 8 + 8 * 1 + 2(a3),G_RECORD + R_D4_E1(a5)
	move.w 8 + 8 * 1 + 6(a3),G_RECORD + R_D4_E1 + 4(a5)
	move.l 8 + 8 * 15 + 2(a3),G_RECORD + R_D4_E15(a5)
	move.w 8 + 8 * 15 + 6(a3),G_RECORD + R_D4_E15 + 4(a5)

	| four blocks of 60 x 40 pixels written into the screen's memory, entries 1, 3, 6 and 9, and a window painted with QuickDraw in the exact
	| color of entry 2 (orange)
	move.w #3,G_RECORD + R_STAGE(a5)
	move.l G_RECORD + R_BASE4(a5),G_BASE(a5)
	move.w G_RECORD + R_D4_ROWBYTES(a5),G_ROWBYTES(a5)
	moveq #1,d5
	move.w #40,d0
	bsr fill4
	moveq #3,d5
	move.w #140,d0
	bsr fill4
	moveq #6,d5
	move.w #240,d0
	bsr fill4
	moveq #9,d5
	move.w #340,d0
	bsr fill4
	move.w #0xFFFF,G_COLOR(a5)
	move.w #0x648A,G_COLOR + 2(a5)
	move.w #0x028C,G_COLOR + 4(a5)
	bsr paint_window
	MARK name_p1
	lea name_g1(pc),a0
	bsr await_file

	| the hardware table of the screen: entry 1 red (a control call of the video driver)
	move.w #4,G_RECORD + R_STAGE(a5)
	lea colors1(pc),a0
	move.l a0,G_ERECORD(a5)
	move.w #-1,G_ERECORD + 4(a5)
	move.w #0,G_ERECORD + 6(a5)
	bsr clear_pb
	move.w G_REF(a5),G_PB + IO_REFNUM(a5)
	move.w #3,G_PB + IO_CSCODE(a5)
	lea G_ERECORD(a5),a0
	move.l a0,G_PB + IO_CSPARAM(a5)
	lea G_PB(a5),a0
	.word _Control
	move.w d0,G_RECORD + R_ERR_SETENT(a5)
	MARK name_p2
	lea name_g2(pc),a0
	bsr await_file

	| 2 bits: entries 1 and 2 (two grays) written into the screen's memory, and the window painted black (entry 3)
	move.w #5,G_RECORD + R_STAGE(a5)
	SETDEPTH 2,0,0
	move.w (sp)+,G_RECORD + R_SET2(a5)
	bsr read_map
	move.w d0,G_RECORD + R_D2_DEPTH(a5)
	move.w d1,G_RECORD + R_D2_ROWBYTES(a5)
	move.l PM_BASEADDR(a2),G_BASE(a5)
	move.w d1,G_ROWBYTES(a5)
	move.l PM_BOUNDS(a2),G_RECORD + R_D2_BOUNDS(a5)
	move.l PM_BOUNDS + 4(a2),G_RECORD + R_D2_BOUNDS + 4(a5)
	bsr read_table
	move.w 6(a3),G_RECORD + R_D2_CTSIZE(a5)
	move.l 8 + 8 * 1 + 2(a3),G_RECORD + R_D2_E1(a5)
	move.w 8 + 8 * 1 + 6(a3),G_RECORD + R_D2_E1 + 4(a5)
	move.l 8 + 8 * 2 + 2(a3),G_RECORD + R_D2_E2(a5)
	move.w 8 + 8 * 2 + 6(a3),G_RECORD + R_D2_E2 + 4(a5)
	moveq #1,d5
	move.w #40,d0
	bsr fill2
	moveq #2,d5
	move.w #140,d0
	bsr fill2
	clr.w G_COLOR(a5)
	clr.w G_COLOR + 2(a5)
	clr.w G_COLOR + 4(a5)
	bsr paint_window
	MARK name_p3
	lea name_g3(pc),a0
	bsr await_file

	| and back to 8 bits
	move.w #6,G_RECORD + R_STAGE(a5)
	SETDEPTH 8,0,0
	move.w (sp)+,G_RECORD + R_SET8(a5)
	bsr read_map
	move.w d0,G_RECORD + R_D8_DEPTH(a5)
	move.w #7,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| read_map: of the main device's pixel map (a2 points to it): d0 = pixelSize, d1 = rowBytes
read_map:
	move.l G_GD(a5),a0
	move.l (a0),a1
	move.l GD_PMAP(a1),a2
	move.l (a2),a2
	move.w PM_PIXELSIZE(a2),d0
	move.w PM_ROWBYTES(a2),d1
	and.w #0x3FFF,d1
	rts

| read_table: a3 = the color table of the main device's pixel map, locked down by its handle
read_table:
	move.l G_GD(a5),a0
	move.l (a0),a1
	move.l GD_PMAP(a1),a2
	move.l (a2),a2
	move.l PM_TABLE(a2),a3
	move.l (a3),a3
	rts

| paint_window: a color window of 60 x 40 pixels at (40, 200) painted in G_COLOR
paint_window:
	tst.l G_WIN(a5)
	bne 1f
	move.w #200,G_RECT(a5)
	move.w #40,G_RECT + 2(a5)
	move.w #240,G_RECT + 4(a5)
	move.w #100,G_RECT + 6(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)
	move.w #2,-(sp)				| plainDBox
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,G_WIN(a5)
	move.l G_WIN(a5),-(sp)
	.word _ShowWindow
1:	move.l G_WIN(a5),-(sp)
	.word _SetPort
	pea G_COLOR(a5)
	.word _RGBForeColor
	clr.w G_RECT(a5)
	clr.w G_RECT + 2(a5)
	move.w #40,G_RECT + 4(a5)
	move.w #60,G_RECT + 6(a5)
	pea G_RECT(a5)
	.word _PaintRect
	rts

| fill4: a block of 60 x 40 pixels of 4 bits, the index d5, at x = d0 (a multiple of 2), y = 100 of the screen's memory
fill4:
	move.b d5,d2
	lsl.b #4,d2
	or.b d5,d2				| both nibbles
	move.l G_BASE(a5),a0
	move.w #100,d1
	mulu.w G_ROWBYTES(a5),d1
	adda.l d1,a0
	and.l #0xFFFF,d0
	lsr.l #1,d0
	adda.l d0,a0
	moveq #39,d3
1:	move.l a0,a1
	moveq #29,d4
2:	move.b d2,(a1)+
	dbra d4,2b
	moveq #0,d1
	move.w G_ROWBYTES(a5),d1
	adda.l d1,a0
	dbra d3,1b
	rts

| fill2: a block of 60 x 40 pixels of 2 bits, the index d5, at x = d0 (a multiple of 4), y = 100
fill2:
	move.b d5,d2
	lsl.b #2,d2
	or.b d5,d2
	move.b d2,d1
	lsl.b #4,d1
	or.b d1,d2				| the index in all four pixels of the byte
	move.l G_BASE(a5),a0
	move.w #100,d1
	mulu.w G_ROWBYTES(a5),d1
	adda.l d1,a0
	and.l #0xFFFF,d0
	lsr.l #2,d0
	adda.l d0,a0
	moveq #39,d3
1:	move.l a0,a1
	moveq #14,d4
2:	move.b d2,(a1)+
	dbra d4,2b
	moveq #0,d1
	move.w G_ROWBYTES(a5),d1
	adda.l d1,a0
	dbra d3,1b
	rts

| await_file: waits, in WaitNextEvent (which runs the event loop of the host), until the file named by (a0) exists in the default directory; the
| host's script makes it after it has taken its screenshot.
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
2:	clr.w -(sp)
	clr.w -(sp)
	pea G_EVENT(a5)
	move.l #6,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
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
| a ColorSpec: value, red, green, blue
colors1:	.word 1, 0xFFFF, 0x0000, 0x0000
result_name:	.byte 14
	.ascii "DEPTH24.result"
title:		.byte 1
	.ascii "d"
name_p1:	.byte 10
	.ascii "DEPTH24.p1"
name_p2:	.byte 10
	.ascii "DEPTH24.p2"
name_p3:	.byte 10
	.ascii "DEPTH24.p3"
name_g1:	.byte 10
	.ascii "DEPTH24.g1"
name_g2:	.byte 10
	.ascii "DEPTH24.g2"
name_g3:	.byte 10
	.ascii "DEPTH24.g3"
