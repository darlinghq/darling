| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the pixmap24 fixture: makes a pixel map with NewPixMap, reads the handle, its master pointer and its colour table handle as a
| program does, asks their sizes with GetHandleSize, disposes of it with DisposPixMap and writes the 32-byte result record to the file
| "PXM1.result" in the default directory. The program has 24-bit addressing (no is32BitCompatible in its SIZE resource), so every handle it is
| given, and every master pointer, must be in its 16 MB (Inside Macintosh: Memory, "24-bit addressing").
	.include "pixmap24.inc"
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
	subq.w #4,sp
	.word _NewPixMap
	move.l (sp)+,d3
	move.l d3,G_RECORD + R_HANDLE(a5)
	beq 20f
	movea.l d3,a0
	move.l (a0),d0
	.word _StripAddress
	move.l d0,G_RECORD + R_MASTER(a5)
	movea.l d3,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SIZE(a5)
	movea.l G_RECORD + R_MASTER(a5),a1
	move.w PM_PIXELSIZE(a1),G_RECORD + R_PIXELSIZE(a5)
	move.l PM_TABLE(a1),d4
	move.l d4,G_RECORD + R_TABLE(a5)
	beq 10f
	movea.l d4,a0
	move.l (a0),d0
	.word _StripAddress
	move.l d0,G_RECORD + R_TMASTER(a5)
	movea.l d4,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_TSIZE(a5)
10:	move.l d3,-(sp)
	.word _DisposPixMap
20:	bsr write_result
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
result_name:	.byte 11
	.ascii "PXM1.result"
