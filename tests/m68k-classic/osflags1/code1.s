| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the osflags1 fixture: main. Calls the Memory Manager's space queries with the trap word's bit 8 set and clear (and the Sys flag),
| writes what they answered to the file OSFLAGS1.result in the default directory, then _ExitToShell.
	.include "osflags1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	.word _PurgeSpace_A		| total in D0, contiguous in A0
	move.l d0,G_RECORD + R_TOTAL_A(a5)
	move.l a0,G_RECORD + R_CONTIG_A(a5)
	move.l #SENTINEL,a0
	.word _PurgeSpace_D		| total in D0, the caller's A0 back
	move.l d0,G_RECORD + R_TOTAL_D(a5)
	move.l a0,G_RECORD + R_KEPT_D(a5)
	.word _MaxBlock_D
	move.l d0,G_RECORD + R_MAXBLOCK_D(a5)
	.word _MaxBlock_A
	move.l d0,G_RECORD + R_MAXBLOCK_A(a5)
	.word _FreeMem_D
	move.l d0,G_RECORD + R_FREE_D(a5)
	.word _FreeMem_A
	move.l d0,G_RECORD + R_FREE_A(a5)
	.word _MaxMem_A
	move.l d0,G_RECORD + R_MAXMEM_A(a5)
	move.l a0,G_RECORD + R_GROW_A(a5)
	move.l #SENTINEL,a0
	.word _MaxMem_D
	move.l d0,G_RECORD + R_MAXMEM_D(a5)
	move.l a0,G_RECORD + R_KEPT_MAXMEM_D(a5)
	.word _PurgeSpaceSys
	move.l d0,G_RECORD + R_SYS_TOTAL(a5)
	move.l a0,G_RECORD + R_SYS_CONTIG(a5)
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

result_name:	.byte 15
	.ascii "OSFLAGS1.result"
