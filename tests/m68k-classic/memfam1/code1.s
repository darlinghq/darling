| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the memfam1 fixture: main. Calls _MaxBlock, _PurgeSpace, _StackSpace, _NewEmptyHandle, _SetPtrSize, _HandleZone and _PtrZone, writes what they
| answered to the file MEMFAM1.result in the default directory, then _ExitToShell.
	.include "memfam1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	.word _MaxBlock
	move.l d0,G_RECORD + R_MAXBLOCK(a5)
	.word _PurgeSpace		| total in D0, contiguous in A0
	move.l d0,G_RECORD + R_TOTAL(a5)
	move.l a0,G_RECORD + R_CONTIG(a5)
	.word _StackSpace
	move.l d0,G_RECORD + R_STACK(a5)
	.word _NewEmptyHandle
	move.l a0,a2
	move.l (a2),G_RECORD + R_EMPTY(a5)
	move.l #200,d0			| a pointer of 200 bytes, shrunk to 64 with SetPtrSize
	.word _NewPtr
	move.l a0,a3
	moveq #64,d0
	.word _SetPtrSize
	move.w 0x220,d3			| MemError
	move.w d3,G_RECORD + R_ERR(a5)
	move.l a3,a0
	.word _GetPtrSize
	move.l d0,G_RECORD + R_SIZE(a5)
	move.l a2,a0
	.word _HandleZone
	cmp.l 0x2AA,a0			| ApplZone
	bne 6f
	move.l a3,a0
	.word _PtrZone
	cmp.l 0x2AA,a0
	bne 6f
	move.w #1,G_RECORD + R_ZONES(a5)
6:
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

result_name:	.byte 14
	.ascii "MEMFAM1.result"
