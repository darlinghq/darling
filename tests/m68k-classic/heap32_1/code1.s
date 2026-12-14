| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the heap32_1 fixture: main. Calls _FlushCodeCache with values in D2 and A2. Writes the 32-byte result record to the file "HEAP32_1.result" in the default
| directory, then _ExitToShell.
	.include "heap32_1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	| many pointer blocks (the last one is recorded), then a locked relocatable blocks of 1 MB (the last one is recorded): the host allocator serves such a run from
	| address space it maps for itself, not from the arena the program started in
	move.w #199,d3
1:	move.l #0x2000,d0
	.word _NewPtr
	move.w d0,G_RECORD + R_ERR(a5)
	dbra d3,1b
	move.l a0,G_RECORD + R_PTR(a5)
	move.w #0,d3
2:	move.l #0x100000,d0
	.word _NewHandle
	move.l a0,a4
	move.w d0,d1
	or.w d1,G_RECORD + R_ERR(a5)
	move.l a4,a0
	.word _MoveHHi
	move.l a4,a0
	.word _HLock
	dbra d3,2b
	move.l (a4),a3
	move.l a3,G_RECORD + R_DEREF(a5)
	| the code of the era clears the top address bit of a block's address, where the Memory Manager of 24-bit mode kept its flags: a byte stored
	| through the cleared address must be the byte at the address
	move.b #0x11,(a3)
	move.l a3,d0
	bclr #31,d0
	move.l d0,a2
	move.b #0x5A,(a2)
	cmp.b #0x5A,(a3)
	bne 2f
	move.w #1,G_RECORD + R_ROUND(a5)
2:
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
	.ascii "HEAP32_1.result"
