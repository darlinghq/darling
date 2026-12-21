| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the gdev1 fixture: main. Calls the four device routines, reads the main device's record, pixel map and color table. Writes the 44-byte result record to the file "GDEV1.result" in the default
| directory, then _ExitToShell.
	.include "gdev1.inc"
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
	.word _InitCursor

	clr.l -(sp)
	.word _GetMainDevice
	move.l (sp)+,d3
	move.l d3,G_RECORD + R_MAIN(a5)
	beq 9f
	move.l d3,a0
	move.l (a0),a0			| the GDevice
	move.l a0,G_RECORD + R_PTR(a5)
	move.w GD_FLAGS(a0),G_RECORD + R_FLAGS(a5)
	move.w GD_RECT + 6(a0),d0
	sub.w GD_RECT + 2(a0),d0
	move.w d0,G_RECORD + R_WIDTH(a5)
	move.w GD_RECT + 4(a0),d0
	sub.w GD_RECT(a0),d0
	move.w d0,G_RECORD + R_HEIGHT(a5)
	move.l GD_PMAP(a0),d1
	move.l d1,G_RECORD + R_PMAP(a5)
	beq 1f
	move.l d1,a1
	move.l (a1),a1			| the PixMap
	move.w PM_PIXELSIZE(a1),G_RECORD + R_DEPTH(a5)
	move.l PM_PMTABLE(a1),d2		| the color table, read through the pixel map as a program does
	move.l d2,G_RECORD + R_CTAB(a5)
	beq 1f
	move.l d2,a2
	move.l (a2),a2			| the ColorTable
	move.l a2,G_RECORD + R_CTPTR(a5)
	move.w CT_SIZE(a2),G_RECORD + R_CTSIZE(a5)
1:
	clr.l -(sp)
	.word _GetDeviceList
	cmp.l (sp)+,d3
	bne 2f
	move.w #1,G_RECORD + R_LIST(a5)
2:	clr.l -(sp)
	.word _GetGDevice
	cmp.l (sp)+,d3
	bne 3f
	move.w #1,G_RECORD + R_CUR(a5)
3:	clr.w -(sp)			| the Boolean result
	move.l d3,-(sp)
	move.w #11,-(sp)		| mainScreen
	.word _TestDeviceAttribute
	move.w (sp)+,G_RECORD + R_ATTR_MAIN(a5)
	clr.w -(sp)
	move.l d3,-(sp)
	move.w #15,-(sp)		| screenActive
	.word _TestDeviceAttribute
	move.w (sp)+,G_RECORD + R_ATTR_ACTIVE(a5)

	| DeviceLoop calls the 68K drawing procedure once for the main screen. allDevices makes an empty region sufficient.
	clr.l -(sp)
	.word _NewRgn
	move.l (sp)+,d4
	move.l d4,-(sp)
	pea device_drawing(pc)
	move.l #CALLBACK_DATA,-(sp)
	move.l #ALL_DEVICES,-(sp)
	.word _DeviceLoop
	move.l d4,-(sp)
	.word _DisposeRgn
9:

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

| PROCEDURE device_drawing(depth, deviceFlags, targetDevice, userData): the Pascal callee removes its 12 bytes of parameters.
device_drawing:
	addq.w #1,G_RECORD + R_LOOP_CALLS(a5)
	move.w 14(sp),G_RECORD + R_LOOP_DEPTH(a5)
	move.w 12(sp),G_RECORD + R_LOOP_FLAGS(a5)
	move.l 8(sp),G_RECORD + R_LOOP_DEVICE(a5)
	move.l 4(sp),G_RECORD + R_LOOP_DATA(a5)
	move.l (sp)+,a0
	lea 12(sp),sp
	jmp (a0)

	.even

result_name:	.byte 12
	.ascii "GDEV1.result"
