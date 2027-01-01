| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the cdef0 fixture: a window with a button of the definition 'CDEF' 128 (NewControl with procID 128 * 16), drawn with
| Draw1Control and asked with TestControl for a point inside it and one outside. Writes "CDEF0.result".
	.include "cdef0.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.w G_CALLS(a5)
	clr.w G_DONE(a5)
	clr.w G_MASK(a5)
	clr.w G_NOCDEF(a5)

	lea G_RECT(a5),a0			| the window: 40,40 to 240,240
	move.w #40,(a0)+
	move.w #40,(a0)+
	move.w #240,(a0)+
	move.w #240,(a0)
	clr.l -(sp)
	clr.l -(sp)
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	clr.w -(sp)
	move.l #-1,-(sp)
	clr.w -(sp)
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,a3

	lea G_BOUNDS(a5),a0			| the button: 20,20 to 40,100 (top, left, bottom, right)
	move.w #20,(a0)+
	move.w #20,(a0)+
	move.w #40,(a0)+
	move.w #100,(a0)
	clr.l -(sp)				| the ControlHandle
	move.l a3,-(sp)
	pea G_BOUNDS(a5)
	pea title(pc)
	move.w #0x0100,-(sp)			| visible
	clr.w -(sp)				| value
	clr.w -(sp)				| min
	move.w #1,-(sp)			| max
	move.w #128 * 16,-(sp)			| procID: the definition 128, variation 0
	clr.l -(sp)				| refCon
	.word _NewControl
	move.l (sp)+,a4
	move.l a4,G_RECORD + R_CONTROL(a5)
	move.l a4,d0
	beq 2f
	move.l a4,-(sp)
	.word _Draw1Control
	clr.w -(sp)
	move.l a4,-(sp)
	move.l #0x001E003C,-(sp)		| v 30, h 60: inside
	.word _TestControl
	move.w (sp)+,G_RECORD + R_INSIDE(a5)
	clr.w -(sp)
	move.l a4,-(sp)
	move.l #0x006400C8,-(sp)		| v 100, h 200: outside
	.word _TestControl
	move.w (sp)+,G_RECORD + R_OUTSIDE(a5)
	move.l a4,-(sp)
	.word _DisposeControl
2:	move.w G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.w G_DONE(a5),G_RECORD + R_DONE(a5)
	move.w G_MASK(a5),G_RECORD + R_MASK(a5)
	move.w G_NOCDEF(a5),G_RECORD + R_NOCDEF(a5)
	move.l a3,-(sp)
	.word _DisposeWindow
	bsr write_result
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
result_name:	.byte 12
	.ascii "CDEF0.result"

title:	.byte 2
	.ascii "OK"
	.even
