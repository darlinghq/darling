| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the rsrchook1 fixture: main. Patches the Resource Manager's check-load vector ($A0FC) with a routine of its own, gets three
| resources and writes what it found (see rsrchook1.inc) to the file "RSRCHOOK1.result", then _ExitToShell.
	.include "rsrchook1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.l G_CALLS(a5)
	move.w #0xFC,d0			| the old vector, to chain to
	.word _GetOSTrapAddress
	move.l a0,G_OLD(a5)
	lea hook(pc),a0
	move.w #0xFC,d0
	.word _SetOSTrapAddress

	clr.l -(sp)			| GetResource('TEST', 128): the hook changes the resource in place
	move.l #0x54455354,-(sp)
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l a0,G_RECORD + R_H1(a5)
	move.l (a0),a1
	move.b (a1),G_RECORD + R_B1(a5)

	clr.l -(sp)			| 129: the hook gives another handle
	move.l #0x54455354,-(sp)
	move.w #129,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l (a0),a1
	move.l (a1),G_RECORD + R_L2(a5)

	clr.l -(sp)			| 130: the hook chains to the default routine
	move.l #0x54455354,-(sp)
	move.w #130,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l (a0),a1
	move.b (a1),G_RECORD + R_B3(a5)
	move.l G_CALLS(a5),G_RECORD + R_CALLS(a5)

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

| The routine in the $A0FC vector: A2 is the resource reference, the handle at 8(A2); it returns the handle in A0.
hook:
	addq.l #1,G_CALLS(a5)
	move.l G_CALLS(a5),d0
	move.l 8(a2),a0
	cmp.l #1,d0
	bne 1f
	move.l (a0),a1
	move.b #0x5A,(a1)		| 'Z'
	rts
1:	cmp.l #2,d0
	bne 2f
	moveq #4,d0
	.word _NewHandle
	move.l (a0),a1
	move.l #0x4E455721,(a1)		| 'NEW!'
	move.l a0,8(a2)
	rts
2:	move.l G_OLD(a5),a1
	jmp (a1)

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
result_name:	.byte 16
	.ascii "RSRCHOOK1.result"
