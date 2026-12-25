| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the partition fixture. The application's SIZE resource asks for a preferred partition of 768 KiB; when the memory is there the
| application gets that size (Inside Macintosh: Macintosh Toolbox Essentials, "The Size Resource"; Inside Macintosh: Processes, the Process
| Manager), so after MaxApplZone the heap runs from ApplZone to ApplLimit over nearly all of it. The port of OpenPort and of OpenCPort draws into
| the screen (Inside Macintosh: Imaging With QuickDraw, "OpenPort", "OpenCPort"), so opening one takes no screen-sized block from the heap. An
| offscreen world's pixel image is a block of the application heap ("Offscreen Graphics Worlds"): a world of 64 KiB takes that much from it and
| gives it back when disposed of, and a world larger than the partition is refused. Writes the result record to "PARTITION1.result".
	.include "partition1.inc"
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

	.word _MaxApplZone
	move.l LM_APPLLIMIT,d0
	sub.l LM_APPLZONE,d0
	move.l d0,G_RECORD + R_ZONE(a5)
	.word _FreeMem
	move.l d0,G_RECORD + R_FREE0(a5)

	pea G_PORT(a5)
	.word _OpenPort
	.word _FreeMem
	move.l d0,G_RECORD + R_FREE1(a5)
	pea G_CPORT(a5)
	.word _OpenCPort
	.word _FreeMem
	move.l d0,G_RECORD + R_FREE2(a5)

	| err = NewGWorld(@gw, 8, (0, 0, 256, 256), NIL, NIL, 0)
	move.w #256,d3
	bsr new_world
	move.w d0,G_RECORD + R_ERR_SMALL(a5)
	bne 2f
	.word _FreeMem
	move.l d0,G_RECORD + R_FREE3(a5)
	move.l G_GW(a5),-(sp)
	move.l #SEL_DISPOSEGWORLD,d0
	.word _QDExtensions
	.word _FreeMem
	move.l d0,G_RECORD + R_FREE4(a5)
2:	| err = NewGWorld(@gw, 8, (0, 0, 1024, 1024), NIL, NIL, 0)
	move.w #1024,d3
	bsr new_world
	move.w d0,G_RECORD + R_ERR_BIG(a5)
	bne 3f
	move.l G_GW(a5),-(sp)
	move.l #SEL_DISPOSEGWORLD,d0
	.word _QDExtensions
3:	bsr write_result
	.word _ExitToShell

| NewGWorld of 8 bits a pixel, d3 x d3 pixels; its result in d0
new_world:
	pea G_RECT(a5)
	clr.w -(sp)
	clr.w -(sp)
	move.w d3,-(sp)
	move.w d3,-(sp)
	.word _SetRect
	subq.l #2,sp
	pea G_GW(a5)
	move.w #8,-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.l #SEL_NEWGWORLD,d0
	.word _QDExtensions
	move.w (sp)+,d0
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
result_name:	.byte 17
	.ascii "PARTITION1.result"
