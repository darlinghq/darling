| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the CopyBits fixture: a pure 68k application that makes a color window and, for offscreen worlds of 8, 16 and 32 bits a pixel,
| paints a red and a blue square in the world and copies the world to the window the way programs of the time did, with the BitMap that
| each port's record holds at offset 2 (Inside Macintosh: Imaging With QuickDraw, "CopyBits": the portBits of a CGrafPort stand for its pixel
| map). It reads three pixels of the window with GetCPixel and writes them to the file "COPYBITS1.result".
	.include "copybits1.inc"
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

	| the screen is of SCREEN_DEPTH bits a pixel: SetDepth(GetMainDevice(), depth, 0, 0)
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	subq.l #2,sp
	move.l a0,-(sp)
	move.w #SCREEN_DEPTH,-(sp)
	clr.w -(sp)
	clr.w -(sp)
	move.w #SEL_SETDEPTH,d0
	.word _PaletteDispatch
	addq.l #2,sp
	lea G_QD_SCREENBITS(a5),a0		| qd.screenBits as it is once the screen has its depth
	lea G_RECORD + R_SB(a5),a1
	moveq #13,d0
2:	move.b (a0)+,(a1)+
	dbra d0,2b
	clr.l -(sp)				| the main device's pixel map: the same fields (a PixMap starts as a BitMap does)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l (a0),a0
	move.l GD_PMAP(a0),a0
	move.l (a0),a0
	lea G_RECORD + R_MD(a5),a1
	moveq #13,d0
2:	move.b (a0)+,(a1)+
	dbra d0,2b
	| the window: 40,40 to 120,200
	pea G_WRECT(a5)
	move.w #40,-(sp)
	move.w #40,-(sp)
	move.w #120,-(sp)
	move.w #200,-(sp)
	.word _SetRect
	clr.l -(sp)
	clr.l -(sp)
	pea G_WRECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible: true
	clr.w -(sp)				| procID: documentProc
	move.l #-1,-(sp)			| behind: in front
	clr.w -(sp)				| goAwayFlag: false
	clr.l -(sp)				| refCon
	.word _NewCWindow
	move.l (sp)+,G_WIN(a5)
	beq 9f

	clr.l -(sp)				| GetPicture(128)
	move.w #128,-(sp)
	.word _GetPicture
	move.l (sp)+,G_PIC(a5)
	pea G_WMGR(a5)				| GetCWMgrPort(@port)
	.word _GetCWMgrPort
	moveq #0,d6				| the way to name the bitmaps
	lea G_RECORD + R_TRIAL(a5),a2
4:	moveq #8,d3
	bsr trial
	lea TRIAL_SIZE(a2),a2
	moveq #16,d3
	bsr trial
	lea TRIAL_SIZE(a2),a2
	moveq #32,d3
	bsr trial
	lea TRIAL_SIZE(a2),a2
	addq.w #1,d6
	cmp.w #VARIANTS,d6
	blt 4b
	move.w d6,G_RECORD + R_NV(a5)
9:	bsr write_result
	.word _ExitToShell

| One world of d3 bits a pixel; the trial record is at a2.
trial:
	pea G_RECT(a5)				| SetRect(@G_RECT, 0, 0, 32, 32)
	clr.w -(sp)
	clr.w -(sp)
	move.w #32,-(sp)
	move.w #32,-(sp)
	.word _SetRect
	subq.l #2,sp				| NewGWorld(@gw, depth, @rect, NIL, NIL, 0)
	pea G_GW(a5)
	move.w d3,-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_NEWGWORLD,d0
	.word _QDExtensions
	move.w (sp)+,d0
	bne trial_done
	clr.l -(sp)				| pm = GetGWorldPixMap(gw); LockPixels(pm)
	move.l G_GW(a5),-(sp)
	move.l #SEL_GETGWORLDPIXMAP,d0
	.word _QDExtensions
	move.l (sp)+,G_PM(a5)
	subq.l #2,sp
	move.l G_PM(a5),-(sp)
	move.l #SEL_LOCKPIXELS,d0
	.word _QDExtensions
	addq.l #2,sp
	pea G_OLDPORT(a5)			| GetGWorld(@oldPort, @oldDevice); SetGWorld(gw, NIL)
	pea G_OLDDEV(a5)
	move.l #SEL_GETGWORLD,d0
	.word _QDExtensions
	move.l G_GW(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_SETGWORLD,d0
	.word _QDExtensions
	pea G_RECT(a5)				| the world is white, with a red square (0, 0, 16, 16) and a blue square (16, 16, 32, 32)
	.word _EraseRect
	.if USE_PICT
	move.l G_PIC(a5),-(sp)			| DrawPicture(pic, @rect): the picture is the red and blue squares on white
	pea G_RECT(a5)
	.word _DrawPicture
	cmp.w #8,d3				| the PICT also draws four black A glyphs with the four text opcodes
	bne 3f
	tst.w d6				| check it once, in the first 8-bit world
	bne 3f
	moveq #4,d4				| a pixel in each A's left-to-right middle stroke
	moveq #4,d5
	bsr black_at
	tst.b d0
	beq 3f
	moveq #12,d4
	moveq #4,d5
	bsr black_at
	tst.b d0
	beq 3f
	moveq #12,d4
	moveq #18,d5
	bsr black_at
	tst.b d0
	beq 3f
	moveq #20,d4
	moveq #20,d5
	bsr black_at
	tst.b d0
	beq 3f
	move.b #1,G_RECORD + R_PICT_TEXT(a5)
3:
	.else
	lea color_red(pc),a0
	move.l a0,-(sp)
	.word _RGBForeColor
	pea G_RECT2(a5)
	clr.w -(sp)
	clr.w -(sp)
	move.w #16,-(sp)
	move.w #16,-(sp)
	.word _SetRect
	pea G_RECT2(a5)
	.word _PaintRect
	lea color_blue(pc),a0
	move.l a0,-(sp)
	.word _RGBForeColor
	pea G_RECT2(a5)
	move.w #16,-(sp)
	move.w #16,-(sp)
	move.w #32,-(sp)
	move.w #32,-(sp)
	.word _SetRect
	pea G_RECT2(a5)
	.word _PaintRect
	.endif
	tst.w d6				| the world's own pixels, for the first way to name the bitmaps only
	bne 8f
	moveq #0,d0
	cmp.w #16,d3
	bne 3f
	moveq #12,d0
3:	cmp.w #32,d3
	bne 4f
	moveq #24,d0
4:	lea G_RECORD + R_WORLD(a5),a4
	add.w d0,a4
	moveq #14,d4
	moveq #14,d5
	move.l a4,a3
	bsr read_color
	moveq #24,d4
	moveq #24,d5
	lea 6(a4),a3
	bsr read_color
8:
	move.l G_OLDPORT(a5),-(sp)		| SetGWorld(oldPort, oldDevice); SetPort(window)
	move.l G_OLDDEV(a5),-(sp)
	move.l #SEL_SETGWORLD,d0
	.word _QDExtensions
	move.l G_WIN(a5),-(sp)
	.word _SetPort
	| CopyBits(src, dst, &rect, &rect, srcCopy, NIL), the bitmaps named as d6 says
	move.l G_GW(a5),a0
	move.l G_WIN(a5),a1
	cmp.w #1,d6
	bne 5f
	move.l G_PM(a5),a0			| the world's PixMap (through its handle)
	move.l (a0),a0
	addq.l #2,a1
	bra 7f
5:	cmp.w #2,d6
	bne 6f
	addq.l #2,a0
	move.l 2(a1),a1			| the window's PixMap (the handle at offset 2 of its record)
	move.l (a1),a1
	bra 7f
6:	addq.l #2,a0
	addq.l #2,a1
	cmp.w #3,d6
	bne 7f
	lea G_QD_SCREENBITS(a5),a1		| qd.screenBits, and the rectangle 100 down and across
	pea G_RECT3(a5)
	move.w #100,-(sp)
	move.w #100,-(sp)
	move.w #132,-(sp)
	move.w #132,-(sp)
	.word _SetRect
	move.l a0,-(sp)
	move.l a1,-(sp)
	pea G_RECT(a5)
	pea G_RECT3(a5)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	move.l G_WMGR(a5),-(sp)			| the pixels are read in the Window Manager's port, in global coordinates
	.word _SetPort
	moveq #114,d4
	moveq #114,d5
	move.l a2,a3
	bsr read_color
	moveq #124,d4
	moveq #124,d5
	lea 6(a2),a3
	bsr read_color
	moveq #104,d4
	moveq #124,d5
	lea 12(a2),a3
	bsr read_color
	bra 10f
7:	move.l a0,-(sp)
	move.l a1,-(sp)
	pea G_RECT(a5)
	pea G_RECT(a5)
	clr.w -(sp)
	clr.l -(sp)
	.word _HidePen				| classic bit-image transfers do not use the graphics pen
	.word _CopyBits
	.word _ShowPen
	| the pixels at (14, 14) (red), (24, 24) (blue) and (4, 24) (neither)
	moveq #14,d4
	moveq #14,d5
	lea 0(a2),a3
	bsr read_color
	moveq #24,d4
	moveq #24,d5
	lea 6(a2),a3
	bsr read_color
	moveq #4,d4
	moveq #24,d5
	lea 12(a2),a3
	bsr read_color
10:
	move.l G_PM(a5),-(sp)			| UnlockPixels; DisposeGWorld
	move.l #SEL_UNLOCKPIXELS,d0
	.word _QDExtensions
	move.l G_GW(a5),-(sp)
	move.l #SEL_DISPOSEGWORLD,d0
	.word _QDExtensions
trial_done:
	rts

| GetCPixel(d4 = h, d5 = v, @G_RGB), the six bytes copied to a3
read_color:
	move.w d4,-(sp)
	move.w d5,-(sp)
	pea G_RGB(a5)
	.word _GetCPixel
	lea G_RGB(a5),a0
	move.l (a0)+,(a3)+
	move.w (a0),(a3)
	rts

| Return d0.b = 1 when GetCPixel(d4 = h, d5 = v) is black, else 0.
black_at:
	move.w d4,-(sp)
	move.w d5,-(sp)
	pea G_RGB(a5)
	.word _GetCPixel
	moveq #0,d0
	tst.l G_RGB(a5)
	bne 1f
	tst.w G_RGB + 4(a5)
	bne 1f
	moveq #1,d0
1:	rts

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
color_red:	.word 0xFFFF, 0, 0
color_blue:	.word 0, 0, 0xFFFF
result_name:	.byte 16
	.ascii "COPYBITS1.result"
title:	.byte 1
	.ascii "T"
	.even
