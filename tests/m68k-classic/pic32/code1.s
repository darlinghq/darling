| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the pic32 fixture: main. Makes a window, gets a picture resource of a frame (GetPicture), erases the window, draws the picture and reads a pixel of the frame. Writes the 32-byte result record to the file "PIC32.result" in the default
| directory, then _ExitToShell.
	.include "pic32.inc"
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
	clr.l -(sp)
	clr.l -(sp)
	pea win_rect(pc)
	pea win_title(pc)
	move.b #1,-(sp)			| visible
	clr.w -(sp)			| procID
	move.l #-1,-(sp)		| in front of all windows
	clr.b -(sp)			| no go-away box
	clr.l -(sp)
	.word _NewWindow
	move.l (sp),G_WINDOW(a5)
	.word _SetPort			| (the window is on the stack)
	pea local_rect(pc)
	.word _EraseRect
	| a picture resource: a frame at 10,10,40,40, in a handle that the Resource Manager made
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetPicture
	move.l (sp)+,G_PIC(a5)
	move.l G_PIC(a5),G_RECORD + R_PIC(a5)
	pea local_rect(pc)
	.word _EraseRect
	move.l G_PIC(a5),-(sp)
	pea pic_rect(pc)
	.word _DrawPicture
	clr.w -(sp)
	move.w #10,-(sp)		| h: the left edge of the frame
	move.w #20,-(sp)		| v
	.word _GetPixel
	move.w (sp)+,d0
	lsr.w #8,d0
	move.w d0,G_RECORD + R_PIXEL(a5)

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

win_rect:	.word 60, 60, 160, 160
local_rect:	.word 0, 0, 100, 100
pic_rect:	.word 10, 10, 40, 40
win_title:	.byte 1
	.ascii "W"
	.even
result_name:	.byte 12
	.ascii "PIC32.result"
