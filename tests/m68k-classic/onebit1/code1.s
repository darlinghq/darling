| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Colors on a black-and-white pixel map: the old-style ForeColor and BackColor give black for every color but white (Imaging With
| QuickDraw, "ForeColor"), and an RGB color is drawn as the nearer of black and white. Each test copies a row of black (or white) source
| bits with srcCopy into a one-bit BitMap that is not a port's, so that the foreground (or background) color makes the pixels.
	.include "onebit1.inc"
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
	move.l #108,d0			| a GrafPort of our own is the current port: the colors are its
	.word _NewPtr
	move.l a0,-(sp)
	.word _OpenPort
	move.w #-1,G_SRC1(a5)
	clr.w G_SRC0(a5)
	lea G_SRC1(a5),a0
	lea G_SRC1_BITS(a5),a1
	bsr make_bits
	lea G_SRC0(a5),a0
	lea G_SRC0_BITS(a5),a1
	bsr make_bits
	lea G_DEST(a5),a0
	lea G_DEST_BITS(a5),a1
	bsr make_bits
	clr.l G_RECT(a5)
	move.l #0x00010008,G_RECT + 4(a5)
	moveq #0,d3			| the index of the test
	| 0: ForeColor(redColor): black source bits become black
	bsr reset_colors
	move.l #REDCOLOR,-(sp)
	.word _ForeColor
	moveq #0,d0
	lea G_SRC1_BITS(a5),a0
	bsr copy_row
	| 1: ForeColor(yellowColor): black too, though yellow is nearer to white
	bsr reset_colors
	move.l #YELLOWCOLOR,-(sp)
	.word _ForeColor
	moveq #0,d0
	lea G_SRC1_BITS(a5),a0
	bsr copy_row
	| 2: RGB dark gray (a quarter of white): black
	bsr reset_colors
	move.w #0x4000,G_RGB(a5)
	move.w #0x4000,G_RGB + 2(a5)
	move.w #0x4000,G_RGB + 4(a5)
	pea G_RGB(a5)
	.word _RGBForeColor
	moveq #0,d0
	lea G_SRC1_BITS(a5),a0
	bsr copy_row
	| 3: RGB light gray (three quarters of white): white
	bsr reset_colors
	move.w #0xC000,G_RGB(a5)
	move.w #0xC000,G_RGB + 2(a5)
	move.w #0xC000,G_RGB + 4(a5)
	pea G_RGB(a5)
	.word _RGBForeColor
	moveq #-1,d0
	lea G_SRC1_BITS(a5),a0
	bsr copy_row
	| 4: ForeColor(whiteColor): white
	bsr reset_colors
	move.l #WHITECOLOR,-(sp)
	.word _ForeColor
	moveq #-1,d0
	lea G_SRC1_BITS(a5),a0
	bsr copy_row
	| 5: BackColor(redColor): white source bits become black
	bsr reset_colors
	move.l #REDCOLOR,-(sp)
	.word _BackColor
	moveq #0,d0
	lea G_SRC0_BITS(a5),a0
	bsr copy_row
	| 6: RGB red as the background: black
	bsr reset_colors
	move.w #0xDD6B,G_RGB(a5)
	move.w #0x08C2,G_RGB + 2(a5)
	move.w #0x06A2,G_RGB + 4(a5)
	pea G_RGB(a5)
	.word _RGBBackColor
	moveq #0,d0
	lea G_SRC0_BITS(a5),a0
	bsr copy_row
	move.w #1,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell
| a0: the address of a row (two bytes), a1: the BitMap to make for it (one row of 8 pixels, two bytes a row)
make_bits:
	move.l a0,(a1)
	move.w #2,4(a1)
	clr.l 6(a1)
	move.l #0x00010008,10(a1)
	rts
reset_colors:
	move.l #BLACKCOLOR,-(sp)
	.word _ForeColor
	move.l #WHITECOLOR,-(sp)
	.word _BackColor
	rts
| d0: the byte the destination starts as, a0: the source BitMap. Copies with srcCopy and files the destination byte as test d3.
copy_row:
	move.b d0,G_DEST(a5)
	move.b d0,G_DEST + 1(a5)
	move.l a0,-(sp)
	pea G_DEST_BITS(a5)
	pea G_RECT(a5)
	pea G_RECT(a5)
	clr.w -(sp)
	clr.l -(sp)
	.word _CopyBits
	lea G_RECORD + R_BYTES(a5),a0
	move.b G_DEST(a5),0(a0,d3.w)
	addq.w #1,d3
	rts
write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 5f
	cmp.w #DUP_FN_ERR,d0
	bne 6f
5:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 6f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
6:	rts
clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
7:	clr.l (a0)+
	dbra d0,7b
	rts
set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts
	.even
result_name:	.byte 14
	.ascii "ONEBIT1.result"
