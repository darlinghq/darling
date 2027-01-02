| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the offscreen world fixture: a pure 68k application that calls the selector-dispatched QDExtensions trap (the selector in D0).
| For 8 and for 32 bits a pixel it makes an offscreen graphics world (NewGWorld), locks its pixels, makes it the current port (SetGWorld),
| erases it and paints a rectangle with the ordinary drawing traps, and reads a pixel inside and a pixel outside the rectangle through the
| pixel map's base address. It also checks GetGWorld and GetPort agree, updates the world with the same size and depth, restores the old
| port and disposes the world. The pixel image must be a relocatable block of the heap (RecoverHandle of the base address). Writes the result record to the file "GWORLD1.result" and calls _ExitToShell.
	.include "gworld1.inc"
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

	moveq #8,d3
	lea G_RECORD + R_TRIAL1(a5),a2
	lea G_RECORD + R_IMAGE1(a5),a3
	bsr trial
	moveq #32,d3
	lea G_RECORD + R_TRIAL2(a5),a2
	lea G_RECORD + R_IMAGE2(a5),a3
	bsr trial
	bsr write_result
	.word _ExitToShell

| One world of d3 bits a pixel; the trial record is at a2.
trial:
	| SetRect(@G_RECT, 0, 0, 16, 16)
	pea G_RECT(a5)
	clr.w -(sp)
	clr.w -(sp)
	move.w #16,-(sp)
	move.w #16,-(sp)
	.word _SetRect
	| err = NewGWorld(@gw, depth, @rect, NIL, NIL, 0)
	subq.l #2,sp
	pea G_GW(a5)
	move.w d3,-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_NEWGWORLD,d0
	.word _QDExtensions
	move.w (sp)+,T_ERR(a2)
	bne trial_done
	| pm = GetGWorldPixMap(gw); LockPixels(pm)
	clr.l -(sp)
	move.l G_GW(a5),-(sp)
	move.l #SEL_GETGWORLDPIXMAP,d0
	.word _QDExtensions
	move.l (sp)+,G_PM(a5)
	subq.l #2,sp
	move.l G_PM(a5),-(sp)
	move.l #SEL_LOCKPIXELS,d0
	.word _QDExtensions
	move.w (sp)+,d0
	lsr.w #8,d0			| a Boolean is in the high byte of its stack slot
	move.w d0,T_LOCK(a2)
	| GetGWorld(@oldPort, @oldDevice); SetGWorld(gw, NIL)
	pea G_OLDPORT(a5)
	pea G_OLDDEV(a5)
	move.l #SEL_GETGWORLD,d0
	.word _QDExtensions
	move.l G_GW(a5),-(sp)
	clr.l -(sp)
	move.l #SEL_SETGWORLD,d0
	.word _QDExtensions
	| the world is the current port for GetGWorld and for GetPort
	clr.l G_TMPPORT(a5)
	pea G_TMPPORT(a5)
	pea G_TMPDEV(a5)
	move.l #SEL_GETGWORLD,d0
	.word _QDExtensions
	move.l G_TMPPORT(a5),d0
	cmp.l G_GW(a5),d0
	bne 1f
	move.w #1,G_RECORD + R_CURGW(a5)
	clr.l G_TMPPORT(a5)
	pea G_TMPPORT(a5)
	.word _GetPort
	move.l G_TMPPORT(a5),d0
	cmp.l G_GW(a5),d0
	bne 1f
	move.w #3,G_RECORD + R_CURGW(a5)
1:	| EraseRect(bounds); PenNormal; PaintRect((2, 2, 8, 8))
	pea G_RECT(a5)
	.word _EraseRect
	.word _PenNormal
	pea G_RECT2(a5)
	move.w #2,-(sp)
	move.w #2,-(sp)
	move.w #8,-(sp)
	move.w #8,-(sp)
	.word _SetRect
	pea G_RECT2(a5)
	.word _PaintRect
	| the pixels, through the pixel map: baseAddr at 0, rowBytes at 4, pixelSize at 32
	move.l G_PM(a5),a0
	move.l (a0),d0
	.word _StripAddress
	move.l d0,a0
	move.l (a0),d0
	.word _StripAddress
	move.l d0,a1			| the base address
	moveq #0,d4
	move.w 4(a0),d4
	and.w #0x3FFF,d4		| rowBytes without the PixMap flag bits
	move.w d4,T_ROWBYTES(a2)
	move.w 32(a0),d2
	move.w d2,T_DEPTH(a2)
	| the pixel image is a relocatable block: RecoverHandle(baseAddr) gives its handle (A0), and the block holds every row
	move.l a1,a0
	.word _RecoverHandle
	move.l a0,d0
	beq 4f
	move.l (a0),d0
	.word _StripAddress
	cmp.l a1,d0
	bne 4f
	move.w #1,I_HANDLE(a3)
	.word _GetHandleSize
	move.l d0,I_SIZE(a3)
4:	move.l G_PM(a5),a0		| the pixel map again (a0, d0 and d1 are not kept by the traps)
	move.l (a0),d0
	.word _StripAddress
	move.l d0,a0
	moveq #1,d6			| bytes a pixel
	cmp.w #32,d2
	bne 2f
	moveq #4,d6
2:	| the pixel at (4, 4) is inside the painted rectangle, the one at (12, 12) outside it
	moveq #4,d5
	mulu.w d4,d5
	move.l d6,d7
	lsl.l #2,d7
	add.l d7,d5
	bsr read_pixel
	move.l d0,T_INSIDE(a2)
	moveq #12,d5
	mulu.w d4,d5
	move.l d6,d7
	lsl.l #3,d7
	move.l d6,d0
	lsl.l #2,d0
	add.l d0,d7
	add.l d7,d5			| 12 * (rowBytes + bytes a pixel)
	bsr read_pixel
	move.l d0,T_OUTSIDE(a2)
	| UpdateGWorld(@gw, depth, @rect, NIL, NIL, 0): the same size and depth
	clr.l -(sp)
	pea G_GW(a5)
	move.w d3,-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_UPDATEGWORLD,d0
	.word _QDExtensions
	move.l (sp)+,G_RECORD + R_UPD(a5)
	| SetGWorld(oldPort, oldDevice); GetGWorld gives the old port again
	move.l G_OLDPORT(a5),-(sp)
	move.l G_OLDDEV(a5),-(sp)
	move.l #SEL_SETGWORLD,d0
	.word _QDExtensions
	clr.l G_TMPPORT(a5)
	pea G_TMPPORT(a5)
	pea G_TMPDEV(a5)
	move.l #SEL_GETGWORLD,d0
	.word _QDExtensions
	move.l G_TMPPORT(a5),d0
	cmp.l G_OLDPORT(a5),d0
	bne 3f
	move.w #1,G_RECORD + R_RESTORED(a5)
3:	| UnlockPixels(pm); DisposeGWorld(gw)
	move.l G_PM(a5),-(sp)
	move.l #SEL_UNLOCKPIXELS,d0
	.word _QDExtensions
	move.l G_GW(a5),-(sp)
	move.l #SEL_DISPOSEGWORLD,d0
	.word _QDExtensions
trial_done:
	rts

| d0 = the pixel at base a1 + d5: a byte (d2 = 8) or a long (32)
read_pixel:
	moveq #0,d0
	cmp.w #32,d2
	beq 1f
	move.b 0(a1,d5.l),d0
	rts
1:	move.l 0(a1,d5.l),d0
	rts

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
result_name:	.byte 14
	.ascii "GWORLD1.result"
