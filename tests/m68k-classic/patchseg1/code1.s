| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the patchseg1 fixture: patches _LoadSeg with code in a block of the heap which gets control back after the original routine,
| by giving it a return address inside the patch; calls into segment 2 and writes the record to "PATCHSEG1.result".
	.include "patchseg1.inc"
	.text
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	move.l #patch_end - patch,d0
	.word _NewPtr
	move.l a0,a4			| the block
	lea patch(pc),a0
	move.l a4,a1
	move.l #patch_end - patch,d0
	.word _BlockMove
	move.w #_LoadSeg,d0
	.word _GetToolTrapAddress
	move.l a0,old - patch(a4)
	move.l a0,a3
	move.l a4,a0
	move.w #_LoadSeg,d0
	.word _SetToolTrapAddress

	jsr JT_OFFSET + 8 + 2(a5)
	move.l d0,G_RECORD + R_SEG(a5)
	jsr JT_OFFSET + 8 + 2(a5)
	move.l d0,G_RECORD + R_AGAIN(a5)
	move.l count - patch(a4),G_RECORD + R_COUNT(a5)

	move.l a3,a0
	move.w #_LoadSeg,d0
	.word _SetToolTrapAddress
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

| The patch, position independent. On entry the stack is as the jump table entry left it: the return address into the entry, the segment
| number. The entry's address is put aside and the original routine gets "back + 6", so that it goes on at "back".
	.even
patch:
	lea saved(pc),a0
	move.l (sp)+,(a0)
	pea back+6(pc)
	move.l old(pc),-(sp)
	rts
back:	lea count(pc),a0
	addq.l #1,(a0)
	move.l saved(pc),a0
	subq.l #6,a0
	jmp (a0)
old:	.long 0
saved:	.long 0
count:	.long 0
patch_end:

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
	.ascii "PATCHSEG1.result"
