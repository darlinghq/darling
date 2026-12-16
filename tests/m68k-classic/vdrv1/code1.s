| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the video driver fixture vdrv1, an application of the time of 256 colors that has the screen to itself (a SIZE resource without
| acceptSuspendResumeEvents; built with WINDOWED=1, one that shares the screen and has a window over the blocks). It asks the driver of the main screen (the gdRefNum of the main device) for the screen's mode, switches it to
| 8 bits, sets entries of the hardware color table with a control call and reads them back with a status call, writes color indexes straight into
| the memory of the main device (its pixel map's baseAddr) and, between four waits for the host's screenshots (a file VDRV1.gN that the host makes), recolors them
| with another control call and fades them with a gamma table. The host's screenshot after each wait is checked by check_shots.py; the
| results of the calls and the device's pixel map go to the file "VDRV1.result", checked by check_result.py. A marker file VDRV1.pN is made
| when phase N has been put on the screen and the program waits (in the event loop) for the file VDRV1.gN.
	.include "vdrv1.inc"
	.text
seg1_start:
	.word 0, 1

| DEVCALL trap, code, record: the call of the driver of the main screen
	.macro DEVCALL trap, code, rec
	bsr clear_pb
	move.w G_RECORD + R_REF(a5),G_PB + IO_REFNUM(a5)
	move.w #\code,G_PB + IO_CSCODE(a5)
	lea \rec(a5),a0
	move.l a0,G_PB + IO_CSPARAM(a5)
	lea G_PB(a5),a0
	.word \trap
	.endm

	.macro SETENTRIES table
	lea \table(pc),a0
	move.l a0,G_ERECORD(a5)
	move.w #-1,G_ERECORD + 4(a5)
	move.w #3,G_ERECORD + 6(a5)
	.endm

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
	.ifdef WINDOWED
	| a program that shares the screen: its window (a document window over the places of the blocks) is a window of the window system,
	| which shows the pixels of its port with the colors of the screen
	clr.l -(sp)
	clr.l -(sp)
	pea rect_win(pc)
	pea title_win(pc)
	move.w #0x0100,-(sp)		| visible
	clr.w -(sp)			| documentProc
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	addq.l #4,sp
	.endif

	move.w #1,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l (a0),a1
	move.w GD_REFNUM(a1),G_RECORD + R_REF(a5)

	| the mode of the screen, the switch to 8 bits (depth mode 131), the mode after
	DEVCALL _Status, 10, G_SWREC
	move.w d0,G_RECORD + R_ERR_CURMODE(a5)
	move.w G_SWREC(a5),G_RECORD + R_MODE0(a5)
	move.w #131,G_SWREC(a5)
	clr.l G_SWREC + 2(a5)
	clr.w G_SWREC + 6(a5)
	DEVCALL _Control, 10, G_SWREC
	move.w d0,G_RECORD + R_ERR_SWITCH(a5)
	DEVCALL _Status, 10, G_SWREC
	move.w G_SWREC(a5),G_RECORD + R_MODE1(a5)

	| the main device now: its pixel map
	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,a0
	move.l (a0),a1
	move.l 34(a1),G_RECORD + R_GDRECT(a5)
	move.l 38(a1),G_RECORD + R_GDRECT + 4(a5)
	move.l GD_PMAP(a1),a2
	move.l (a2),a2
	move.l (a2),G_BASE(a5)
	move.l (a2),G_RECORD + R_BASE(a5)
	move.w PM_ROWBYTES(a2),d0
	and.w #0x3FFF,d0
	move.w d0,G_ROWBYTES(a5)
	move.w d0,G_RECORD + R_ROWBYTES(a5)
	move.l PM_BOUNDS(a2),G_RECORD + R_BOUNDS(a5)
	move.l PM_BOUNDS + 4(a2),G_RECORD + R_BOUNDS + 4(a5)
	move.w PM_PIXELSIZE(a2),G_RECORD + R_DEPTH(a5)

	| the colors of entries 10 to 13 (the value fields name the entries), read back
	move.w #2,G_RECORD + R_STAGE(a5)
	SETENTRIES colors1
	DEVCALL _Control, 3, G_ERECORD
	move.w d0,G_RECORD + R_ERR_SETENT(a5)
	lea G_SPECS(a5),a0
	moveq #31,d1
2:	clr.b (a0)+
	dbra d1,2b
	move.w #10,G_SPECS(a5)
	move.w #11,G_SPECS + 8(a5)
	move.w #12,G_SPECS + 16(a5)
	move.w #13,G_SPECS + 24(a5)
	lea G_SPECS(a5),a0
	move.l a0,G_ERECORD(a5)
	move.w #-1,G_ERECORD + 4(a5)
	move.w #3,G_ERECORD + 6(a5)
	DEVCALL _Status, 3, G_ERECORD
	move.w d0,G_RECORD + R_ERR_GETENT(a5)
	move.w G_SPECS + 8(a5),G_RECORD + R_GOT_INDEX(a5)
	move.w G_SPECS + 10(a5),G_RECORD + R_GOT_RGB(a5)
	move.w G_SPECS + 12(a5),G_RECORD + R_GOT_RGB + 2(a5)
	move.w G_SPECS + 14(a5),G_RECORD + R_GOT_RGB + 4(a5)

	| four blocks of 60 x 40 pixels written into the screen's memory, entries 10 to 13
	moveq #10,d5
	move.w #40,d0
	bsr fill
	moveq #11,d5
	move.w #140,d0
	bsr fill
	moveq #12,d5
	move.w #240,d0
	bsr fill
	moveq #13,d5
	move.w #340,d0
	bsr fill
	move.w #3,G_RECORD + R_STAGE(a5)
	MARK name_p1
	lea name_g1(pc),a0
	bsr await_file

	| the same pixels with other colors in the table
	move.w #4,G_RECORD + R_STAGE(a5)
	SETENTRIES colors2
	DEVCALL _Control, 3, G_ERECORD
	MARK name_p2
	lea name_g2(pc),a0
	bsr await_file

	| the driver's gamma table, then a table of zeros (everything is black), then none (the colors are back)
	move.w #5,G_RECORD + R_STAGE(a5)
	DEVCALL _Status, 8, G_GREC
	move.w d0,G_RECORD + R_ERR_GETGAMMA(a5)
	move.l G_GREC(a5),a0
	move.l a0,G_RECORD + R_GAMMA_PTR(a5)
	move.w 6(a0),G_RECORD + R_GAMMA_CHAN(a5)
	move.w 8(a0),G_RECORD + R_GAMMA_CNT(a5)
	move.w 10(a0),G_RECORD + R_GAMMA_WIDTH(a5)
	lea G_GAMMA(a5),a0
	moveq #66,d1
3:	clr.l (a0)+
	dbra d1,3b
	move.w #1,G_GAMMA + 6(a5)
	move.w #256,G_GAMMA + 8(a5)
	move.w #8,G_GAMMA + 10(a5)
	lea G_GAMMA(a5),a0
	move.l a0,G_GREC(a5)
	DEVCALL _Control, 4, G_GREC
	move.w d0,G_RECORD + R_ERR_SETGAMMA(a5)
	MARK name_p3
	lea name_g3(pc),a0
	bsr await_file
	clr.l G_GREC(a5)
	DEVCALL _Control, 4, G_GREC
	move.w d0,G_RECORD + R_ERR_GAMMA_NIL(a5)
	MARK name_p4
	lea name_g4(pc),a0
	bsr await_file

	| a driver number that is none of the screens', and a status call that the driver does not have
	move.w #6,G_RECORD + R_STAGE(a5)
	move.w G_RECORD + R_REF(a5),-(sp)
	move.w #77,G_RECORD + R_REF(a5)
	DEVCALL _Status, 10, G_SWREC
	move.w d0,G_RECORD + R_ERR_BADREF(a5)
	move.w (sp)+,G_RECORD + R_REF(a5)
	DEVCALL _Status, 99, G_SWREC
	move.w d0,G_RECORD + R_ERR_BADCODE(a5)
	move.w #7,G_RECORD + R_STAGE(a5)
	bsr write_result
	.word _ExitToShell

| fill: a block of 60 x 40 bytes of d5 at x = d0, y = 100 of the screen's memory
fill:
	move.l G_BASE(a5),a0
	move.w #100,d1
	mulu.w G_ROWBYTES(a5),d1
	adda.l d1,a0
	and.l #0xFFFF,d0
	adda.l d0,a0
	moveq #39,d3
1:	move.l a0,a1
	moveq #59,d4
2:	move.b d5,(a1)+
	dbra d4,2b
	moveq #0,d1
	move.w G_ROWBYTES(a5),d1
	adda.l d1,a0
	dbra d3,1b
	rts

| await_file: waits, in WaitNextEvent (which runs the event loop of the host), until the file named by (a0) exists in the default directory; the
| host's script makes it after it has taken its screenshot. (The event loop does not wait in real time, so this is a count of passes: about a minute at most.)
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
| ColorSpecs: value, red, green, blue
colors1:	.word 10, 0xFFFF, 0x0000, 0x0000
		.word 11, 0x0000, 0xFFFF, 0x0000
		.word 12, 0x0000, 0x0000, 0xFFFF
		.word 13, 0xFFFF, 0x9999, 0x0000
colors2:	.word 10, 0xFFFF, 0xFFFF, 0x0000
		.word 11, 0x0000, 0xFFFF, 0xFFFF
		.word 12, 0xFFFF, 0x0000, 0xFFFF
		.word 13, 0x8080, 0x8080, 0x8080
	.ifdef WINDOWED
rect_win:	.word 60, 20, 420, 460		| top, left, bottom, right (global): over the blocks (x 40 to 400, y 100 to 140)
title_win:	.byte 8
	.ascii "vdrv1win"
	.even
	.endif
result_name:	.byte 12
	.ascii "VDRV1.result"
name_p1:	.byte 8
	.ascii "VDRV1.p1"
name_p2:	.byte 8
	.ascii "VDRV1.p2"
name_p3:	.byte 8
	.ascii "VDRV1.p3"
name_p4:	.byte 8
	.ascii "VDRV1.p4"
name_g1:	.byte 8
	.ascii "VDRV1.g1"
name_g2:	.byte 8
	.ascii "VDRV1.g2"
name_g3:	.byte 8
	.ascii "VDRV1.g3"
name_g4:	.byte 8
	.ascii "VDRV1.g4"
