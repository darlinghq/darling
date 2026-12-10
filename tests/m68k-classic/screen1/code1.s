| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the 1-bit screen fixture. Starts the Toolbox, reads qd.screenBits and the low-memory globals of the screen, writes a
| black block straight into the screen's bits, makes a GrafPort draw into a BitMap of its own (OpenPort, SetPortBits), fills a
| rectangle there, copies the image to the screen with CopyBits, and writes the result record to the file "SCRN1.result".
| Then it waits for events for HOLD_PASSES passes (so that the screen can be photographed) and calls _ExitToShell.
	.include "screen1.inc"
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

	| qd.screenBits: base address, row size, bounds (top, left, bottom, right)
	move.l G_QD_SCREENBITS(a5),a2
	move.l a2,d0
	beq nobase
	bset #0,G_RECORD + R_FLAGS + 1(a5)
	cmp.l LM_ScrnBase,a2
	bne 2f
	bset #1,G_RECORD + R_FLAGS + 1(a5)
2:	move.w G_QD_SCREENBITS + 4(a5),d3
	move.w d3,G_RECORD + R_ROWBYTES(a5)
	cmp.w LM_ScreenRow,d3
	bne 3f
	bset #2,G_RECORD + R_FLAGS + 1(a5)
3:	move.w G_QD_SCREENBITS + 10(a5),G_RECORD + R_BOTTOM(a5)
	move.w G_QD_SCREENBITS + 12(a5),G_RECORD + R_RIGHT(a5)
	and.l #0xFFFF,d3			| d3 = rowBytes

	| a black block of 64 x 40 pixels at (80,100) written straight into the screen: byte 10 of rows 100 to 139, 8 bytes wide
	move.l #100,d4
	mulu.w d3,d4
	lea (a2,d4.l),a3
	moveq #39,d1
4:	lea 10(a3),a0
	moveq #7,d0
5:	move.b #0xFF,(a0)+
	dbra d0,5b
	add.l d3,a3
	dbra d1,4b
	| read a byte of it back
	move.l #100,d4
	mulu.w d3,d4
	cmp.b #0xFF,10(a2,d4.l)
	bne 6f
	bset #3,G_RECORD + R_FLAGS + 1(a5)
6:
	| the application's own image: cleared; its BitMap (baseAddr, rowBytes, bounds 0,0,32,64)
	lea G_BUF(a5),a0
	moveq #BUF_ROWS * BUF_ROWBYTES / 4 - 1,d0
7:	clr.l (a0)+
	dbra d0,7b
	lea G_BITS(a5),a0
	lea G_BUF(a5),a1
	move.l a1,(a0)
	move.w #BUF_ROWBYTES,4(a0)
	clr.w 6(a0)
	clr.w 8(a0)
	move.w #BUF_ROWS,10(a0)
	move.w #64,12(a0)

	| a GrafPort of our own that draws into that image; its port rectangle is the image's
	pea G_PORT(a5)
	.word _OpenPort
	pea G_BITS(a5)
	.word _SetPortBits
	lea G_PORT(a5),a0
	clr.w 16(a0)
	clr.w 18(a0)
	move.w #BUF_ROWS,20(a0)
	move.w #64,22(a0)
	| a black fill of (0,0)-(16,32): 16 rows, 32 pixels
	pea fill_rect(pc)
	pea G_QD_BLACK(a5)
	.word _FillRect
	lea G_BUF(a5),a0
	move.l (a0),G_RECORD + R_BUF0(a5)
	move.l 20 * BUF_ROWBYTES(a0),G_RECORD + R_BUF20(a5)

	| CopyBits(&image, &screenBits, srcRect, dstRect, srcCopy, nil): the image goes to (200,304) of the screen
	pea G_BITS(a5)
	pea G_QD_SCREENBITS(a5)
	pea src_rect(pc)
	pea dst_rect(pc)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	| TextBox draws "Hello" into the lower right quarter of the image, (16,32)-(32,64) (SetFontLock has nothing to do and returns)
	move.w #0x0100,-(sp)
	.word _SetFontLock
	pea hello_text(pc)
	move.l #5,-(sp)
	pea text_rect(pc)
	clr.w -(sp)			| teJustLeft
	.word _TETextBox
	lea G_BUF(a5),a0
	lea 16 * BUF_ROWBYTES + 4(a0),a0	| row 16, byte 4
	moveq #0,d2
	moveq #15,d1
8:	moveq #3,d0
9:	tst.b (a0)+
	beq 11f
	addq.l #1,d2
11:	dbra d0,9b
	lea BUF_ROWBYTES - 4(a0),a0
	dbra d1,8b
	move.l d2,G_RECORD + R_TEXT(a5)
	| GetPattern(128): the handle's pattern
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetPattern
	move.l (sp)+,d0
	beq 12f
	move.l d0,a0
	move.l (a0),a0
	move.l (a0),G_RECORD + R_PAT(a5)
12:
	| the screen's bytes where the black rows and the white rows went: byte 38, rows 200 and 216
	move.l #200,d4
	mulu.w d3,d4
	move.l 38(a2,d4.l),G_RECORD + R_COPY_IN(a5)
	move.l #216,d4
	mulu.w d3,d4
	move.l 38(a2,d4.l),G_RECORD + R_COPY_OUT(a5)
nobase:
	bsr write_result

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
	.word _ExitToShell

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
fill_rect:	.word 0, 0, 16, 32		| top, left, bottom, right
src_rect:	.word 0, 0, 32, 64
dst_rect:	.word 200, 304, 232, 368
text_rect:	.word 16, 32, 32, 64
hello_text:	.ascii "Hello"
	.even
result_name:	.byte 12
	.ascii "SCRN1.result"
