| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the control drawing fixture ctl1 (Inside Macintosh volume I and Macintosh Toolbox Essentials, Control Manager: the
| standard controls and their parts). A document window, content (50, 20, 250, 420), with, in local coordinates:
|   an active vertical scroll bar (10, 10, 150, 26), value 0 of 0 to 10;
|   an inactive vertical scroll bar (10, 40, 150, 56), value 0 of 0 to 10, HiliteControl 255;
|   an active horizontal scroll bar (160, 10, 176, 200), value 5 of 0 to 10;
|   a push button (20, 100, 40, 180) "OK", a check box (60, 100, 76, 220) "Check" that is on, a radio button (90, 100, 106, 220)
|   "Radio" that is on.
| The update events are answered with DrawControls, then DrawControls once more; the pixels of the window's port go to CTL.r1
| (GetPixel), for check_result.py.
	.include "ctl1.inc"
	.text
seg1_start:
	.word 0, 1

	| NewControl(window, rect, title, TRUE, value, 0, max, proc, 0) into G_CTL(a5)
	.macro CONTROL tl, br, title, value, max, proc
	move.l #\tl,G_RECT(a5)
	move.l #\br,G_RECT + 4(a5)
	clr.l -(sp)
	move.l G_W(a5),-(sp)
	pea G_RECT(a5)
	pea \title(pc)
	move.b #1,-(sp)
	move.w #\value,-(sp)
	clr.w -(sp)
	move.w #\max,-(sp)
	move.w #\proc,-(sp)
	clr.l -(sp)
	.word _NewControl
	move.l (sp)+,G_CTL(a5)
	.endm

main:
	lea G_CTL(a5),a0
	move.w #BELOW_A5 / 4 - 2,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_R + R_MAGIC(a5)
	move.w #PIX_W,G_R + R_WIDTH(a5)
	move.w #PIX_H,G_R + R_HEIGHT(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	move.w #1,G_R + R_STAGE(a5)
	move.l #0x00320014,G_RECT(a5)
	move.l #0x00FA01A4,G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.b #1,-(sp)
	move.w #DOCUMENT_PROC,-(sp)
	move.l #-1,-(sp)
	clr.b -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_W(a5)
	beq done
	move.l G_W(a5),-(sp)
	.word _SetPort

	move.w #2,G_R + R_STAGE(a5)
	CONTROL 0x000A000A, 0x0096001A, empty, 0, 10, SCROLL_BAR_PROC
	CONTROL 0x000A0028, 0x00960038, empty, 0, 10, SCROLL_BAR_PROC
	move.l G_CTL(a5),G_B(a5)
	CONTROL 0x00A0000A, 0x00B000C8, empty, 5, 10, SCROLL_BAR_PROC
	CONTROL 0x00140064, 0x002800B4, ok, 0, 1, PUSH_BUT_PROC
	CONTROL 0x003C0064, 0x004C00DC, check, 1, 1, CHECK_BOX_PROC
	CONTROL 0x005A0064, 0x006A00DC, radio, 1, 1, RADIO_BUT_PROC
	tst.l G_CTL(a5)
	beq done
	move.l G_B(a5),-(sp)
	move.w #INACTIVE_PART,-(sp)
	.word _HiliteControl

	move.w #3,G_R + R_STAGE(a5)
	bsr drain
	move.l G_W(a5),-(sp)
	.word _DrawControls

	move.w #4,G_R + R_STAGE(a5)
	move.l #PIX_SIZE,d0
	.word _NewPtrClear
	move.l a0,G_BUF(a5)
	beq done
	move.l a0,a3
	moveq #0,d4			| v
1:	moveq #0,d3			| h
2:	clr.w -(sp)
	move.w d3,-(sp)
	move.w d4,-(sp)
	.word _GetPixel
	move.b (sp)+,d0
	beq 3f
	move.w d4,d1
	mulu #ROWBYTES,d1
	move.w d3,d2
	lsr.w #3,d2
	ext.l d2
	add.l d2,d1
	move.w d3,d2
	not.w d2
	and.w #7,d2
	bset d2,0(a3,d1.l)
3:	addq.w #1,d3
	cmp.w #PIX_W,d3
	blt 2b
	addq.w #1,d4
	cmp.w #PIX_H,d4
	blt 1b
	move.w #5,G_R + R_STAGE(a5)
done:
	bsr write_file
	.word _ExitToShell

| Takes the update events for 60 calls of GetNextEvent, each one answered with BeginUpdate, DrawControls and EndUpdate
drain:
	move.w #60,d6
1:	clr.w -(sp)
	move.w #UPDATE_MASK,-(sp)
	pea G_EVENT(a5)
	.word _GetNextEvent
	move.b (sp)+,d0
	beq 2f
	cmp.w #UPDATE_EVT,G_EVENT(a5)
	bne 2f
	move.l G_EVENT + 2(a5),d5
	move.l d5,-(sp)
	.word _BeginUpdate
	move.l d5,-(sp)
	.word _DrawControls
	move.l d5,-(sp)
	.word _EndUpdate
2:	subq.w #1,d6
	bne 1b
	rts

| Writes the header and the pixels to CTL.r1
write_file:
	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	lea name_r1(pc),a1
	move.l a1,G_PB + IO_NAMEPTR(a5)
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_R(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #R_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	cmp.w #5,G_R + R_STAGE(a5)
	bne 15f
	move.l G_BUF(a5),G_PB + IO_BUFFER(a5)
	move.l #PIX_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l #R_SIZE,G_PB + IO_POSOFFSET(a5)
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
title:	.byte 1
	.ascii "W"
	.even
empty:	.byte 0
	.even
ok:	.byte 2
	.ascii "OK"
	.even
check:	.byte 5
	.ascii "Check"
	.even
radio:	.byte 5
	.ascii "Radio"
	.even
name_r1:	.byte 6
	.ascii "CTL.r1"
